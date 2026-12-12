// Windows x86 integration test. Run with a directory of original texture
// payloads indexed by their lowercase SHA-256 hash. No game process needed.
#include "../src/options/ps-prompts.cpp"
#include <cassert>
#include <vector>
#include <fstream>
#include <string>

static std::vector<DWORD> pixels(IDirect3DTexture9* texture, const Target& t)
{
    Com<IDirect3DDevice9> device;
    Com<IDirect3DSurface9> src, dst;
    assert(SUCCEEDED(texture->GetDevice(&device.p)));
    assert(SUCCEEDED(texture->GetSurfaceLevel(0, &src.p)));
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(t.width,t.height,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&dst.p,nullptr)));
    assert(SUCCEEDED(copySurface(dst.p,nullptr,nullptr,src.p,nullptr,nullptr,1,0)));
    D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(dst->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    std::vector<DWORD> data(t.width*t.height);
    for (unsigned y=0; y<t.height; ++y)
        std::memcpy(&data[y*t.width],static_cast<BYTE*>(lock.pBits)+y*lock.Pitch,t.width*4);
    dst->UnlockRect();
    return data;
}

int main(int argc,char** argv)
{
    assert(argc==2);
    for (unsigned input : {0u,1u,~0u})
        assert(!usePS(Mode::PlayStation,input,nullptr,13));
    for (auto id : {"05C4054C-","09CC054C-","0CE6054C-","0df2054c-","0268054C-","0BA0054C-"})
        assert(usePS(Mode::Auto,3,id,0));
    for (unsigned type : {5,12,13}) assert(usePS(Mode::Auto,2,nullptr,type));
    for (unsigned type : {0,1,2,3,4,10,14}) assert(!usePS(Mode::Auto,2,"05C4054C-",type));
    assert(!usePS(Mode::Auto,3,"028E045E-",13));
    assert(!usePS(Mode::Original,3,"0CE6054C-",13));
    auto lib=LoadLibraryW(L"d3dx9_43.dll");
    assert(lib);
    std::vector<BYTE> image(0x1388000);
    game=image.data();
    field<Load>(0x1710d18)=reinterpret_cast<Load>(GetProcAddress(lib,"D3DXCreateTextureFromFileInMemoryEx"));
    initPrompts(game,L".\\ps-test.ini");
    assert(load && copySurface && filterTexture && shaProvider);
    auto& current = field<DWORD>(0xc06f44);
    assert(!psControllerText(5, false));
    for (unsigned i=0; i<10000; ++i) {
        for (unsigned type : {5, 12, 13}) {
            current=2;
            selectSlot(i%4,type);
            assert(psActive());
            assert(!std::strcmp(psControllerText(5,false),"MANDO PLAYSTATION"));
            for (unsigned locale=0; locale<=8; ++locale) {
                assert(*psControllerText(locale,true) && *psControllerText(locale,false));
                assert(*psControlHelp(locale));
            }
            current=1;
            assert(!psActive() && psControllerText(5,true));
            current=2;
            selectSlot(i%4,2);
            assert(!psActive() && !psControllerText(5,true) && !psControllerText(5,false));
        }
        std::strcpy(&field<char>(0xc66c38),"05C4054C-");
        promptDirectPad();
        assert(current==3 && psActive() && psControllerText(5,false));
        std::strcpy(&field<char>(0xc66c38),"028E045E-");
        promptDirectPad();
        assert(!psActive() && !psControllerText(5,false));
    }
    std::puts("40000 PlayStation to Xbox cycles passed");
    HWND window=CreateWindowW(L"STATIC",L"Elpestis test",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(window);
    Com<IDirect3D9> d3d; d3d.p=Direct3DCreate9(D3D_SDK_VERSION);
    D3DPRESENT_PARAMETERS pp{};
    pp.BackBufferWidth=64;pp.BackBufferHeight=64;pp.BackBufferFormat=D3DFMT_X8R8G8B8;pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    Com<IDirect3DDevice9> device;
    for (auto type : {D3DDEVTYPE_HAL, D3DDEVTYPE_REF, D3DDEVTYPE_NULLREF}) {
        HRESULT hr=d3d->CreateDevice(0,type,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device.p);
        std::printf("D3D9 device %d: %lx\n",type,hr); if(SUCCEEDED(hr)) break;
    }
    if (!device.p) return 4;
    unsigned tested=0;
    for(const auto& t:targets){
        std::string path=std::string(argv[1])+"/";
        for(BYTE b:t.digest){char s[3];std::snprintf(s,sizeof s,"%02x",b);path+=s;}
        std::ifstream in(path,std::ios::binary);
        if (!in) continue;
        std::vector<char> bytes(t.size);in.read(bytes.data(),t.size);
        assert(in && identify(bytes.data(),t.size)==&t);
        bytes.back()^=1;assert(!identify(bytes.data(),t.size));bytes.back()^=1;
        Com<IDirect3DTexture9> src;
        assert(SUCCEEDED(promptLoad(device.p,bytes.data(),t.size,UINT(-2),UINT(-2),0,0,D3DFMT_UNKNOWN,
                 D3DPOOL_MANAGED,2,2,0,nullptr,nullptr,&src.p)));
        auto before=pixels(src.p,t);
        auto& input=field<DWORD>(0xc06f44);
        std::strcpy(&field<char>(0xc66c38),"0CE6054C-");
        promptDirectPad();
        auto* alt=static_cast<IDirect3DTexture9*>(promptSelect(src.p));
        if (alt==src.p){std::printf("Failed: %s\n",path.c_str());return 2;}
        assert(alt->GetLevelCount()==src->GetLevelCount());
        assert(SUCCEEDED(device->SetTexture(0,alt)));
        input=0;assert(promptSelect(src.p)==src.p);
        input=2;selectSlot(1,3);assert(promptSelect(src.p)==src.p);
        selectSlot(0,13);assert(promptSelect(src.p)==alt);
        assert(SUCCEEDED(device->SetTexture(0,nullptr)));
        auto after=pixels(alt,t);
        assert(before==pixels(src.p,t));
        unsigned totalChanged=0;
        for(unsigned j=t.first;j<t.first+t.count;++j){
            auto& c=cells[j]; unsigned changed=0;
            for(int y=c.top;y<c.bottom;++y)for(int x=c.left;x<c.right;++x){
                auto i=y*t.width+x;
                changed+=before[i]!=after[i];
                after[i]=before[i];
            }
            if(t.width!=1920) assert(changed);
            totalChanged+=changed;
        }
        assert(totalChanged && after==before);
        ++tested;
    }
    std::printf("D3D9 textures checked: %u of %u\n",tested,static_cast<unsigned>(std::size(targets)));
    return tested==std::size(targets)?0:3;
}
