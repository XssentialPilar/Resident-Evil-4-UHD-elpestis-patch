// Optional PlayStation input for RE4 1.1.0. All device operations happen on
// the game's input thread. The imported XInput functions remain untouched.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "ps-hid.h"
#include "ps-haptics.h"
#include "ps-recognition.h"
#include <commctrl.h>
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdio>
#include <cwchar>

namespace {
#define PAD_FUNCTIONS(X) \
    X(GetVersion) X(SetHint) X(InitSubSystem) X(QuitSubSystem) X(free) \
    X(SetGamepadEventsEnabled) X(SetJoystickEventsEnabled) X(UpdateGamepads) \
    X(GetGamepads) X(GetGamepadVendorForID) X(GetGamepadProductForID) \
    X(GetRealGamepadTypeForID) X(OpenGamepad) X(CloseGamepad) X(GamepadConnected) \
    X(GetGamepadAxis) X(GetGamepadButton) X(GetGamepadSensorData) X(GamepadHasSensor) \
    X(SetGamepadSensorEnabled) X(GetGamepadTouchpadFinger) X(GetNumGamepadTouchpads) \
    X(GetGamepadPath) X(GetGamepadConnectionState) X(GetGamepadPowerInfo) X(SetGamepadLED) \
    X(RumbleGamepad) X(SendGamepadEffect) X(SetGamepadPlayerIndex)
struct Api {
#define DECLARE(f) decltype(&SDL_##f) f = nullptr;
    PAD_FUNCTIONS(DECLARE)
#undef DECLARE
    bool bind(HMODULE mod) {
        if (!mod) return false;
#define RESOLVE(f) f = reinterpret_cast<decltype(f)>(GetProcAddress(mod,"SDL_" #f)); if (!f) return false;
        PAD_FUNCTIONS(RESOLVE)
#undef RESOLVE
        return GetVersion() == SDL_VERSION;
    }
} api;
#undef PAD_FUNCTIONS

struct Options {
    bool enabled, sixaxis, triggers, lights, touch, motion, trace, usb;
    int sensitivity;
    WORD edge[4];
    wchar_t library[MAX_PATH], log[MAX_PATH];
} cfg{};

struct Pad {
    SDL_Gamepad* handle;
    UsbHaptics* usb;
    SDL_JoystickID id;
    unsigned product, family;
    bool gyro, accel, touch, adaptive;
    bool engaged, touching, calibrated;
    float baseX, baseZ, fingerX, fingerY, rotX, rotY;
    ULONGLONG sample, battery;
    unsigned resistance;
    XINPUT_STATE state;
};
Pad pads[4]{};
bool occupied[4]{};
bool ready, stopped, probing;
ULONGLONG nextScan;
DWORD threadId;
HWND window;
decltype(&nativePadRead) originalRead;
decltype(&nativePadWrite) originalWrite;
decltype(&nativePadCaps) originalCaps;
int (__cdecl* originalClaim)(const GUID*);

void report(const char* event, unsigned slot, const Pad& pad)
{
    if (!cfg.trace && (pad.handle || !cfg.log[0])) return;
    HANDLE f = CreateFileW(cfg.log,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
                           nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    char line[180];
    int n = std::snprintf(line,sizeof line,
        "HID %s slot=%u %04X:%04X family=%u connection=%d gyro=%d accel=%d touch=%d adaptive=%d\r\n",
        event,slot,pad.product>>16,pad.product&65535,pad.family,
        pad.handle ? int(api.GetGamepadConnectionState(pad.handle)) : 0,
        pad.gyro,pad.accel,pad.touch,pad.adaptive);
    DWORD written;
    if (n > 0 && n < int(sizeof line)) WriteFile(f,line,n,&written,nullptr);
    CloseHandle(f);
}

// SDL supplies the USB or Bluetooth framing, sequence number and checksum.
// The only writable fields here are the two trigger effects. No audio routing.
void resistance(Pad& pad, unsigned level)
{
    if (!pad.adaptive || level == pad.resistance) return;
    Uint8 effect[47]{};
    effect[0] = 0x0c;
    effect[10] = effect[21] = level ? 0x01 : 0x05;
    if (level) {
        effect[11] = 46;
        effect[12] = level == 2 ? 84 : 54;
        effect[22] = 52;
        effect[23] = 38;
    }
    if (api.SendGamepadEffect(pad.handle,effect,sizeof effect)) pad.resistance = level;
    else if (!pad.resistance) pad.adaptive = false;
}

void neutral(Pad& pad)
{
    resistance(pad,0);
    if (pad.usb) driveActuators(pad.usb,0,0);
    else api.RumbleGamepad(pad.handle,0,0,0);
    pad.engaged = pad.touching = false;
    pad.rotX = pad.rotY = 0;
    pad.sample = 0;
}

void release(unsigned i)
{
    auto& pad = pads[i];
    if (!pad.handle) return;
    report("close",i,pad);
    neutral(pad);
    closeActuators(pad.usb);
    api.CloseGamepad(pad.handle);
    pad = {};
}

void finish()
{
    stopped = true;
    if (!ready) return;
    for (unsigned i=0;i<4;++i) release(i);
    api.QuitSubSystem(SDL_INIT_GAMEPAD);
    ready = false;
}

LRESULT CALLBACK lifecycle(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR key,DWORD_PTR)
{
    if (msg == WM_DEVICECHANGE) nextScan = 0;
    if (msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !wp)) {
        for (Pad& pad : pads) if (pad.handle) neutral(pad);
    }
    if (msg == WM_DESTROY) {
        RemoveWindowSubclass(hwnd,lifecycle,key);
        finish();
    }
    return DefSubclassProc(hwnd,msg,wp,lp);
}

bool start()
{
    if (!cfg.enabled || stopped || probing) return false;
    if (ready) return GetCurrentThreadId() == threadId;
    threadId = GetCurrentThreadId();
    probing = true;
    HMODULE lib = LoadLibraryExW(cfg.library,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!api.bind(lib)) {
        report("library-unavailable",0,{});
        if (lib) FreeLibrary(lib);
        stopped = true;
        return false;
    }
    // Only HIDAPI owns hardware here. Never recurse into RE4's DirectInput proxy.
    for (auto hint : {SDL_HINT_JOYSTICK_DIRECTINPUT, SDL_HINT_XINPUT_ENABLED,
                      SDL_HINT_JOYSTICK_RAWINPUT, SDL_HINT_JOYSTICK_WGI, SDL_HINT_WINDOWS_GAMEINPUT})
        api.SetHint(hint,"0");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3,cfg.sixaxis ? "0" : "1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3_SIXAXIS_DRIVER,cfg.sixaxis ? "1" : "0");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5,"1");
    api.SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS,"auto");
    if (!api.InitSubSystem(SDL_INIT_GAMEPAD)) {
        report("init-failed",0,{});
        stopped = true;
        return false;
    }
    api.SetGamepadEventsEnabled(false);
    api.SetJoystickEventsEnabled(false);
    window = FindWindowA("RE4HDWnd",nullptr);
    if (window && GetWindowThreadProcessId(window,nullptr)==threadId)
        SetWindowSubclass(window,lifecycle,1,0);
    else window = nullptr;
    ready = true;
    probing = false;
    report("ready",0,{});
    return true;
}

unsigned familyOf(SDL_GamepadType type)
{
    switch (type) {
    case SDL_GAMEPAD_TYPE_PS3: return 12;
    case SDL_GAMEPAD_TYPE_PS4: return 5;
    case SDL_GAMEPAD_TYPE_PS5: return 13;
    default: return 0;
    }
}

void scan(ULONGLONG now)
{
    nextScan = now + 500;
    // Reserve physical Xbox slots first. A Steam-routed PS pad already has
    // input and feedback. Leave that family with Steam rather than opening it twice.
    unsigned routed[4]{};
    for (unsigned i=0;i<4;++i) {
        XINPUT_STATE xbox{};
        occupied[i] = originalRead(i,&xbox) == ERROR_SUCCESS;
        if (occupied[i]) routed[i] = steamDeviceType(i);
    }
    auto delegated = [&](unsigned family) {
        return std::find(std::begin(routed),std::end(routed),family) != std::end(routed);
    };
    for (unsigned i=0;i<4;++i) {
        Pad& p = pads[i];
        if (p.handle && (occupied[i] || !api.GamepadConnected(p.handle) || delegated(p.family))) release(i);
    }
    int count = 0;
    auto ids = api.GetGamepads(&count);
    for (int j=0;ids && j<count;++j) {
        auto id = ids[j];
        unsigned product = prompts::productKey(api.GetGamepadVendorForID(id),api.GetGamepadProductForID(id));
        if (!prompts::knownProduct(product) && product != 0x25630523) continue;
        unsigned family = familyOf(api.GetRealGamepadTypeForID(id));
        if (!family || delegated(family)) continue;
        unsigned slot = 4;
        for (unsigned i=0;i<4;++i) {
            if (pads[i].id == id) { slot = 4; break; }
            if (slot == 4 && !occupied[i] && !pads[i].handle) slot = i;
        }
        if (slot == 4) continue;
        auto handle = api.OpenGamepad(id);
        if (!handle) continue;
        Pad& p = pads[slot];
        p.handle = handle;
        p.product = product;
        p.id = id;
        p.family = family;
        api.SetGamepadPlayerIndex(handle,slot);
        auto sensor = [&](SDL_SensorType t) {
            return cfg.motion && api.GamepadHasSensor(handle,t) && api.SetGamepadSensorEnabled(handle,t,true);
        };
        p.gyro = sensor(SDL_SENSOR_GYRO);
        p.accel = sensor(SDL_SENSOR_ACCEL);
        p.touch = cfg.touch && api.GetNumGamepadTouchpads(handle)>0;
        p.adaptive = cfg.triggers && (product == 0x054c0ce6 || product == 0x054c0df2);
        if (cfg.usb && (product==0x054c0ce6 || product==0x054c0df2) &&
            api.GetGamepadConnectionState(handle)==SDL_JOYSTICK_CONNECTION_WIRED)
            p.usb=openActuators(api.GetGamepadPath(handle));
        report(p.usb ? "open-usb-haptics" : "open",slot,p);
    }
    api.free(ids);
}

SHORT stick(float value)
{
    return static_cast<SHORT>(std::clamp(value,-32768.f,32767.f));
}

bool sample(Pad& p, SDL_SensorType kind, float (&data)[3])
{
    if (!api.GetGamepadSensorData(p.handle,kind,data,3)) return false;
    for (float axis : data) if (!std::isfinite(axis) || std::abs(axis)>100.f) return false;
    return true;
}

void motion(Pad& p, XINPUT_GAMEPAD& out, ULONGLONG now)
{
    bool down = false;
    float x = 0, y = 0, pressure = 0;
    if (p.touch && !api.GetGamepadTouchpadFinger(p.handle,0,0,&down,&x,&y,&pressure)) down = false;
    if (!std::isfinite(x) || !std::isfinite(y)) down = false;
    bool held = out.bLeftTrigger > (p.engaged ? 25 : 36);
    if (!held || !p.engaged || now-p.sample > 150) {
        p.rotX = p.rotY = 0;
        p.touching = p.calibrated = false;
    }
    float dt = std::clamp(float(now-p.sample)*.001f,.001f,.05f);
    p.sample = now;
    p.engaged = held;
    resistance(p, held ? (out.bRightTrigger > 95 ? 2 : 1) : 0);
    if (!held || !cfg.motion) return;

    float a[3]{}, g[3]{};
    bool accel = p.accel && sample(p,SDL_SENSOR_ACCEL,a);
    bool gyro = p.gyro && sample(p,SDL_SENSOR_GYRO,g);
    float vx = 0, vy = 0;
    if (gyro) {
        // Project yaw onto gravity so rotation still tracks with a tilted pad.
        float mag = std::hypot(a[1],a[2]);
        vx = accel && mag>6 && mag<13 ? -(a[1]*g[1]+a[2]*g[2])/mag : -g[1];
        vy = g[0];
    } else if (accel) {
        // SDL's PS3 HID driver exposes acceleration only. Centre on each hold.
        if (!p.calibrated) {
            p.baseX=a[0]; p.baseZ=a[2]; p.calibrated=true;
        }
        vx = (a[0]-p.baseX)*.36f;
        vy = (p.baseZ-a[2])*.36f;
    }
    if (down && p.touching) {
        vx += std::clamp((x-p.fingerX)*.60f/dt,-2.f,2.f);
        vy += std::clamp((p.fingerY-y)*.60f/dt,-2.f,2.f);
    }
    p.touching=down;
    p.fingerX=x;
    p.fingerY=y;
    float alpha = 1.f - std::exp(-dt*50.f);
    auto mix = [&](float& smooth, float rate, SHORT& axis) {
        smooth += (rate-smooth)*alpha;
        if (std::abs(smooth)<(gyro ? .035f : .085f)) return;
        // Compensate the original right-stick threshold only when starting
        // from rest. RE4 still applies its sensitivity and inversion settings.
        float delta = smooth * cfg.sensitivity * 135.f;
        if (std::abs(int(axis))<8689) axis = stick(std::copysign(8700.f,delta)+delta);
        else axis = stick(axis+delta);
    };
    mix(p.rotX,vx,out.sThumbRX);
    mix(p.rotY,vy,out.sThumbRY);
}

void readPad(Pad& p, XINPUT_STATE& state, ULONGLONG now)
{
    XINPUT_GAMEPAD gamepad{};
    const auto axis = [&](SDL_GamepadAxis a) { return int(api.GetGamepadAxis(p.handle,a)); };
    const auto pressed = [&](SDL_GamepadButton button) { return api.GetGamepadButton(p.handle,button); };
    gamepad.sThumbLX = SHORT(axis(SDL_GAMEPAD_AXIS_LEFTX));
    gamepad.sThumbLY = stick(-axis(SDL_GAMEPAD_AXIS_LEFTY));
    gamepad.sThumbRX = SHORT(axis(SDL_GAMEPAD_AXIS_RIGHTX));
    gamepad.sThumbRY = stick(-axis(SDL_GAMEPAD_AXIS_RIGHTY));
    gamepad.bLeftTrigger = BYTE(std::max(0,axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER)) >> 7);
    gamepad.bRightTrigger = BYTE(std::max(0,axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) >> 7);
    // SDL's first 15 standard buttons in SDL_GamepadButton order. Guide is reserved.
    constexpr WORD map[] = {XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,
        XINPUT_GAMEPAD_BACK,0,XINPUT_GAMEPAD_START,XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB,
        XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_DPAD_UP,
        XINPUT_GAMEPAD_DPAD_DOWN,XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT};
    static_assert(std::size(map)==SDL_GAMEPAD_BUTTON_DPAD_RIGHT+1);
    for (unsigned b=0;b<std::size(map);++b)
        if (map[b] && pressed(SDL_GamepadButton(b))) gamepad.wButtons |= map[b];
    if (cfg.touch && pressed(SDL_GAMEPAD_BUTTON_TOUCHPAD)) gamepad.wButtons |= XINPUT_GAMEPAD_BACK;
    if (p.product==0x054c0df2) {
        for (int b=0;b<4;++b)
            if (cfg.edge[b] && pressed(SDL_GamepadButton(SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1+b)))
                gamepad.wButtons |= cfg.edge[b];
    }
    motion(p,gamepad,now);
    if (cfg.lights && p.family!=12 && now >= p.battery) {
        int charge = -1;
        auto supply = api.GetGamepadPowerInfo(p.handle,&charge);
        if (supply==SDL_POWERSTATE_ON_BATTERY && charge>=0 && charge<=15)
            api.SetGamepadLED(p.handle,160,26,6);
        else if (supply==SDL_POWERSTATE_CHARGING) api.SetGamepadLED(p.handle,90,50,2);
        else api.SetGamepadLED(p.handle,10,48,100);
        p.battery=now+10000;
    }
    if (std::memcmp(&gamepad,&p.state.Gamepad,sizeof gamepad)!=0) {
        p.state.Gamepad=gamepad;
        ++p.state.dwPacketNumber;
    }
    state=p.state;
}
} // namespace

void initPlayStationHID(BYTE* image, const wchar_t* ini)
{
    originalRead = *reinterpret_cast<decltype(originalRead)*>(image+0x1310ca8);
    originalWrite = *reinterpret_cast<decltype(originalWrite)*>(image+0x1310ca4);
    originalCaps = *reinterpret_cast<decltype(originalCaps)*>(image+0x1310cac);
    originalClaim = reinterpret_cast<decltype(originalClaim)>(image+0x636b);
    auto number = [&](const wchar_t* key,int def) {
        return int(GetPrivateProfileIntW(L"CONTROLLER",key,def,ini));
    };
    auto name = std::wcsrchr(ini,L'\\');
    if (!name || std::wcslen(ini)+24 >= MAX_PATH) return;
    cfg.library[name-ini+1]=0;
    std::wcsncpy(cfg.library,ini,name-ini+1);
    std::wcscat(cfg.library,L"Elpestis-SDL3.dll");
    if (number(L"PromptTrace",0)) {
        std::wcscpy(cfg.log,ini);
        std::wcscat(cfg.log,L".prompts.log");
    } else {
        std::wcsncpy(cfg.log,ini,name-ini+1);
        cfg.log[name-ini+1]=0;
        std::wcscat(cfg.log,L"re4_tweaks-compat.log");
    }
    cfg.usb = number(L"USBHaptics",1)!=0;
    cfg.enabled = number(L"PlayStationHID",1)!=0;
    cfg.trace = number(L"PromptTrace",0)!=0;
    cfg.sixaxis = number(L"PS3SixaxisDriver",0)!=0;
    cfg.triggers = number(L"AdaptiveTriggers",1)!=0;
    cfg.lights = number(L"ControllerLights",1)!=0;
    cfg.touch = number(L"ControllerTouchpad",1)!=0;
    cfg.sensitivity = std::clamp(number(L"MotionSensitivity",100),0,200);
    cfg.motion = cfg.sensitivity>0;
    cfg.edge[0] = WORD(number(L"EdgeRight",0));
    cfg.edge[1] = WORD(number(L"EdgeLeft",0));
    cfg.edge[2] = WORD(number(L"EdgeFnRight",0));
    cfg.edge[3] = WORD(number(L"EdgeFnLeft",0));
}

unsigned hidDeviceType(unsigned index)
{
    return index<4 && ready && !occupied[index] ? pads[index].family : 0;
}

int __cdecl nativePadClaim(const GUID* guid)
{
    if (!guid) return 0;
    if (originalClaim(guid)) return 1;
    unsigned product = prompts::productKey(LOWORD(guid->Data1),HIWORD(guid->Data1));
    if ((prompts::knownProduct(product) || product==0x25630523) && start()) {
        api.UpdateGamepads();
        scan(GetTickCount64());
        for (auto& p : pads) if (p.handle && p.product==product) return 1;
    }
    return 0;
}

DWORD WINAPI nativePadRead(DWORD index, XINPUT_STATE* state)
{
    DWORD result = originalRead(index,state);
    if (index>=4 || !state || !start()) return result;
    ULONGLONG now = GetTickCount64();
    if (!index) {
        api.UpdateGamepads();
        if (now>=nextScan) scan(now);
    }
    if (result==ERROR_SUCCESS) {
        if (!occupied[index]) nextScan=0;
        occupied[index]=true;
        if (pads[index].handle) release(index);
        return result;
    }
    if (occupied[index]) nextScan=0;
    occupied[index]=false;
    auto& p=pads[index];
    if (!p.handle || result!=ERROR_DEVICE_NOT_CONNECTED) return result;
    if (!api.GamepadConnected(p.handle)) {
        release(index);
        nextScan=0;
        return result;
    }
    if (window && GetForegroundWindow()!=window) {
        *state={};
        return ERROR_SUCCESS;
    }
    updateActuators(p.usb);
    readPad(p,*state,now);
    return ERROR_SUCCESS;
}

DWORD WINAPI nativePadWrite(DWORD index, XINPUT_VIBRATION* vibration)
{
    if (!hidDeviceType(index) || !vibration) return originalWrite(index,vibration);
    if (GetCurrentThreadId()!=threadId || (window && GetForegroundWindow()!=window)) return ERROR_SUCCESS;
    // Renewed by the game. A finite pulse also cuts off if the game stops updating.
    if (pads[index].usb) driveActuators(pads[index].usb,vibration->wLeftMotorSpeed,vibration->wRightMotorSpeed);
    else api.RumbleGamepad(pads[index].handle,vibration->wLeftMotorSpeed,vibration->wRightMotorSpeed,350);
    return ERROR_SUCCESS;
}

DWORD WINAPI nativePadCaps(DWORD index, DWORD flags, XINPUT_CAPABILITIES* caps)
{
    if (!hidDeviceType(index) || !caps) return originalCaps(index,flags,caps);
    *caps={};
    caps->Type=XINPUT_DEVTYPE_GAMEPAD;
    caps->SubType=XINPUT_DEVSUBTYPE_GAMEPAD;
    caps->Gamepad={0xf3ff,255,255,32767,32767,32767,32767};
    caps->Vibration={65535,65535};
    return ERROR_SUCCESS;
}
