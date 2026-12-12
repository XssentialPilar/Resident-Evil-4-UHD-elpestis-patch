#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "ps-haptics.h"
#include <setupapi.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ks.h>
#include <ksmedia.h>
#include <memory>
#include <new>

namespace {
// DEVPKEY_Device_ContainerId and PKEY_Device_ContainerId have the same value.
constexpr GUID containerKey{0x8c7ed206,0x3f8a,0x4827,{0xb3,0xab,0xae,0x9e,0x1f,0xae,0xfc,0x6c}};
constexpr DEVPROPKEY deviceKey{containerKey,2};
constexpr PROPERTYKEY audioKey{containerKey,2};

bool physicalContainer(const char* path, GUID& id)
{
    wchar_t wide[1024];
    if (!path || !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path,-1,wide,1024)) return false;
    HDEVINFO set=SetupDiCreateDeviceInfoList(nullptr,nullptr);
    if (set==INVALID_HANDLE_VALUE) return false;
    SP_DEVICE_INTERFACE_DATA iface{};
    iface.cbSize=sizeof iface;
    SP_DEVINFO_DATA item{};
    item.cbSize=sizeof item;
    DEVPROPTYPE type{};
    DWORD bytes=0;
    bool ok=false;
    if (SetupDiOpenDeviceInterfaceW(set,wide,0,&iface)) {
        SetupDiGetDeviceInterfaceDetailW(set,&iface,nullptr,0,&bytes,&item);
        ok=GetLastError()==ERROR_INSUFFICIENT_BUFFER &&
           SetupDiGetDevicePropertyW(set,&item,&deviceKey,&type,reinterpret_cast<BYTE*>(&id),
                                     sizeof id,&bytes,0) &&
           type==DEVPROP_TYPE_GUID && bytes==sizeof id && id!=GUID_NULL;
    }
    SetupDiDestroyDeviceInfoList(set);
    return ok;
}

template<class T> struct Ref {
    T* ptr=nullptr;
    ~Ref() { if (ptr) ptr->Release(); }
    T* operator->() const { return ptr; }
};

bool matches(IMMDevice* endpoint, const GUID& id)
{
    Ref<IPropertyStore> props;
    if (FAILED(endpoint->OpenPropertyStore(STGM_READ,&props.ptr))) return false;
    PROPVARIANT val{};
    bool ok=SUCCEEDED(props->GetValue(audioKey,&val)) && val.vt==VT_CLSID && val.puuid && *val.puuid==id;
    PropVariantClear(&val);
    return ok;
}

bool quad(const WAVEFORMATEX& fmt)
{
    if (fmt.nChannels!=4 || fmt.nSamplesPerSec!=48000 || fmt.wBitsPerSample!=32 ||
        fmt.nBlockAlign!=16 || fmt.wFormatTag!=WAVE_FORMAT_EXTENSIBLE ||
        fmt.cbSize<sizeof(WAVEFORMATEXTENSIBLE)-sizeof(WAVEFORMATEX)) return false;
    auto& ext=reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(fmt);
    return ext.SubFormat==KSDATAFORMAT_SUBTYPE_IEEE_FLOAT &&
           (ext.dwChannelMask==0x33 || ext.dwChannelMask==0x603);
}
}

struct UsbHaptics {
    bool balance=false;
    IAudioClient* client=nullptr;
    IAudioRenderClient* output=nullptr;
    UINT32 capacity=0;
    ActuatorSignal wave;
    WORD low=0,high=0;
    ULONGLONG until=0;
    ~UsbHaptics() {
        if (client) client->Stop();
        if (output) output->Release();
        if (client) client->Release();
        if (balance) CoUninitialize();
    }
    bool start(IMMDevice* endpoint) {
        if (FAILED(endpoint->Activate(__uuidof(IAudioClient),CLSCTX_INPROC_SERVER,nullptr,
                                      reinterpret_cast<void**>(&client)))) return false;
        WAVEFORMATEX* fmt=nullptr;
        if (FAILED(client->GetMixFormat(&fmt))) return false;
        bool ok=quad(*fmt) && SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_NOPERSIST,600000,0,fmt,nullptr));
        CoTaskMemFree(fmt);
        return ok && SUCCEEDED(client->GetBufferSize(&capacity)) && capacity>0 &&
               SUCCEEDED(client->GetService(__uuidof(IAudioRenderClient),reinterpret_cast<void**>(&output))) &&
               SUCCEEDED(client->Start());
    }
};

UsbHaptics* openActuators(const char* path)
{
    GUID id{};
    if (!physicalContainer(path,id)) return nullptr;
    std::unique_ptr<UsbHaptics> stream(new(std::nothrow) UsbHaptics);
    if (!stream) return nullptr;
    HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr!=RPC_E_CHANGED_MODE) return nullptr;
    stream->balance=SUCCEEDED(hr);
    Ref<IMMDeviceEnumerator> enumerator;
    Ref<IMMDeviceCollection> endpoints;
    UINT count=0;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,
                                 __uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(&enumerator.ptr))) ||
        FAILED(enumerator->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&endpoints.ptr)) ||
        FAILED(endpoints->GetCount(&count))) return nullptr;
    for (UINT i=0;i<count;++i) {
        Ref<IMMDevice> endpoint;
        if (SUCCEEDED(endpoints->Item(i,&endpoint.ptr)) && matches(endpoint.ptr,id)) {
            if (stream->start(endpoint.ptr)) return stream.release();
            break;
        }
    }
    return nullptr;
}

void closeActuators(UsbHaptics*& stream)
{
    delete stream;
    stream=nullptr;
}

void driveActuators(UsbHaptics* stream, WORD low, WORD high)
{
    stream->low=low;
    stream->high=high;
    stream->until=GetTickCount64()+350;
}

void updateActuators(UsbHaptics*& stream)
{
    if (!stream) return;
    UINT32 used=0;
    if (FAILED(stream->client->GetCurrentPadding(&used)) || used>stream->capacity)
        return closeActuators(stream);
    if (GetTickCount64()>=stream->until) stream->low=stream->high=0;
    if (!stream->low && !stream->high && !stream->wave.gain[0] && !stream->wave.gain[1]) return;
    if (used==stream->capacity) return;
    UINT32 count=stream->capacity-used;
    BYTE* data=nullptr;
    if (FAILED(stream->output->GetBuffer(count,&data))) return closeActuators(stream);
    stream->wave.render(reinterpret_cast<float*>(data),count,stream->low,stream->high);
    if (FAILED(stream->output->ReleaseBuffer(count,0))) closeActuators(stream);
}
