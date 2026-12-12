// Real SDL gamepad API with virtual devices. No kernel driver or game required.
#include "../src/options/ps-hid.cpp"
#include <cassert>

unsigned steamType, xbox = 4;
unsigned steamDeviceType(unsigned i) { return i==xbox ? steamType : 0; }
unsigned pulses, light, level, calls;

int main()
{
    std::setbuf(stdout,nullptr);
    ActuatorSignal signal;
    float data[4096];
    signal.render(data,1024,65535,65535);
    for (unsigned i=0;i<1024;++i) {
        assert(data[4*i]==0 && data[4*i+1]==0);
        assert(std::abs(data[4*i+2])<=.18f && std::abs(data[4*i+3])<=.13f);
    }
    assert(signal.gain[0]>.15f && signal.gain[1]>.11f);
    for (int i=0;i<4;++i) signal.render(data,1024,0,0);
    assert(!signal.gain[0] && !signal.gain[1]);
    assert(!openActuators(nullptr) && !openActuators("invalid"));
    std::puts("Quad USB synthesis, silent fronts, bounded output and release passed");
    DWORD n=GetModuleFileNameW(nullptr,cfg.library,MAX_PATH);
    assert(n && n<MAX_PATH-24);
    std::wcscpy(std::wcsrchr(cfg.library,L'\\')+1,L"Elpestis-SDL3.dll");
    cfg.enabled=cfg.motion=cfg.lights=cfg.touch=cfg.triggers=true;
    cfg.sensitivity=100;
    cfg.edge[0]=XINPUT_GAMEPAD_Y;
    originalRead=[](DWORD i,XINPUT_STATE* s) WINAPI -> DWORD {
        if (i!=xbox) return ERROR_DEVICE_NOT_CONNECTED;
        *s={}; s->Gamepad.wButtons=XINPUT_GAMEPAD_B;
        return ERROR_SUCCESS;
    };
    originalCaps=[](DWORD,DWORD,XINPUT_CAPABILITIES*) WINAPI -> DWORD { return 801; };
    originalWrite=[](DWORD,XINPUT_VIBRATION*) WINAPI -> DWORD { return 802; };
    originalClaim=[](const GUID*) {return 0;};
    assert(start());
    auto dll=GetModuleHandleW(L"Elpestis-SDL3.dll");
#define FN(name) auto name=reinterpret_cast<decltype(&SDL_##name)>(GetProcAddress(dll,"SDL_" #name)); assert(name)
    FN(AttachVirtualJoystick); FN(DetachVirtualJoystick); FN(GetGamepadJoystick);
    FN(SetJoystickVirtualAxis); FN(SetJoystickVirtualButton); FN(SendJoystickVirtualSensorData);
    FN(SetJoystickVirtualTouchpad);
    SDL_VirtualJoystickSensorDesc sensors[]={{SDL_SENSOR_ACCEL,100},{SDL_SENSOR_GYRO,100}};
    SDL_VirtualJoystickTouchpadDesc touch{1,{}};
    SDL_VirtualJoystickDesc desc{};
    desc.version=sizeof desc;
    desc.name="Elpestis virtual gamepad";
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.vendor_id=0x054c;
    desc.naxes=SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
    desc.sensors=sensors;
    desc.touchpads=&touch;
    desc.Rumble=[](void*,Uint16 lo,Uint16 hi) { if (lo==1234 && hi==5678) ++pulses;return true; };
    desc.SetLED=[](void*,Uint8,Uint8,Uint8) { ++light;return true; };
    desc.SetSensorsEnabled=[](void*,bool) {return true;};
    desc.SendEffect=[](void*,const void* data,int size) {
        const auto* bytes=static_cast<const Uint8*>(data);
        assert(size==47 && bytes[0]==12 && bytes[10]==bytes[21]);
        level=bytes[10]==5 ? 0 : bytes[12];
        ++calls;
        return true;
    };
    for (unsigned product : {0x0268,0x05c4,0x09cc,0x0ba0,0x0ce6,0x0df2}) {
        desc.product_id=product;
        desc.nsensors=product==0x0268 ? 1 : 2;
        desc.ntouchpads=product!=0x0268;
        auto id=AttachVirtualJoystick(&desc);
        assert(id);
        api.UpdateGamepads();
        std::printf("Device %04x SDL family %d\n",product,api.GetRealGamepadTypeForID(id));
        GUID guid{(product<<16)|0x054c,0,0,{0,0,0x50,0x49,0x44,0x56,0x49,0x44}};
        assert(nativePadClaim(&guid));
        assert(pads[0].id==id && hidDeviceType(0) && pads[0].accel);
        assert(pads[0].gyro==(product!=0x0268));
        auto js=GetGamepadJoystick(pads[0].handle);
        XINPUT_STATE state{};
        XINPUT_CAPABILITIES caps{};
        assert(!nativePadCaps(0,1,&caps) && caps.SubType==XINPUT_DEVSUBTYPE_GAMEPAD);
        assert(nativePadCaps(1,1,&caps)==801);
        assert(SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_SOUTH,true));
        assert(SetJoystickVirtualAxis(js,SDL_GAMEPAD_AXIS_LEFTY,-32768));
        assert(SetJoystickVirtualAxis(js,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,32767));
        float accel[3]={0,9.81f,0};
        assert(SendJoystickVirtualSensorData(js,SDL_SENSOR_ACCEL,1,accel,3));
        assert(!nativePadRead(0,&state));
        assert(state.Gamepad.wButtons==XINPUT_GAMEPAD_A && state.Gamepad.sThumbLY==32767);
        assert(state.Gamepad.bLeftTrigger==255);
        if (product==0x0268) accel[0]=3.f;
        else {
            float g[3]={1,-1,0};
            assert(SendJoystickVirtualSensorData(js,SDL_SENSOR_GYRO,2,g,3));
            assert(SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_TOUCHPAD,true));
            assert(SetJoystickVirtualTouchpad(js,0,0,true,.5f,.5f,.5f));
        }
        assert(SendJoystickVirtualSensorData(js,SDL_SENSOR_ACCEL,2,accel,3));
        if (product==0x0df2) assert(SetJoystickVirtualButton(js,SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,true));
        assert(SetJoystickVirtualAxis(js,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,32767));
        pads[0].sample=GetTickCount64()-20;
        assert(!nativePadRead(0,&state));
        assert(state.Gamepad.sThumbRX>8689);
        if (product!=0x0268) assert((state.Gamepad.wButtons&XINPUT_GAMEPAD_BACK) && pads[0].touching);
        if (product==0x0df2) assert(state.Gamepad.wButtons&XINPUT_GAMEPAD_Y);
        bool dual=product==0x0ce6||product==0x0df2;
        assert(level==(dual ? 84u : 0u));
        auto packet=state.dwPacketNumber;
        assert(SetJoystickVirtualAxis(js,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,-32768));
        assert(!nativePadRead(0,&state));
        assert(!level && !state.Gamepad.sThumbRX && state.dwPacketNumber!=packet);
        XINPUT_VIBRATION v{1234,5678};
        unsigned before=pulses;
        assert(!nativePadWrite(0,&v) && pulses==before+1);
        assert(nativePadWrite(1,&v)==802);
        xbox=0;
        assert(!nativePadRead(0,&state) && state.Gamepad.wButtons==XINPUT_GAMEPAD_B);
        assert(!hidDeviceType(0));
        scan(GetTickCount64());
        assert(hidDeviceType(1));
        steamType=hidDeviceType(1);
        scan(GetTickCount64());
        assert(!hidDeviceType(1));
        steamType=0; xbox=4;
        scan(GetTickCount64());
        assert(hidDeviceType(0));
        assert(DetachVirtualJoystick(id));
        assert(nativePadRead(0,&state)==ERROR_DEVICE_NOT_CONNECTED && !hidDeviceType(0));
    }
    assert(pulses==6 && light>=5 && calls>=6);
    finish();
    std::puts("Virtual gamepads, routing, sensors, touch, Edge, lights, effects and reconnect passed");
}
