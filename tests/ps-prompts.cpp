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
    for (auto id : {"05C4054C-0000-0000-0000-504944564944","09CC054C-0000-0000-0000-504944564944","0CE6054C-0000-0000-0000-504944564944","0df2054c-0000-0000-0000-504944564944","0268054C-0000-0000-0000-504944564944","0BA0054C-0000-0000-0000-504944564944"})
        assert(usePS(Mode::Auto,3,id,0));
    for (unsigned type : {5,12,13}) assert(usePS(Mode::Auto,2,nullptr,type));
    for (unsigned type : {0,1,2,3,4,10,14}) assert(!usePS(Mode::Auto,2,"05C4054C-0000-0000-0000-504944564944",type));
    assert(!usePS(Mode::Auto,3,"028E045E-0000-0000-0000-504944564944",13));
    assert(!usePS(Mode::Original,3,"0CE6054C-0000-0000-0000-504944564944",13));
    static_assert(std::size(products)==222);
    unsigned prev=0;
    for (auto k : products) {
        char guid[48];
        assert(k>prev);
        prev=k;
        std::snprintf(guid,sizeof guid,"%04X%04X-0000-0000-0000-504944564944",k&65535,k>>16);
        assert(directProduct(guid)==k && directStyle(k));
    }
    for (auto k : {0x0c120ef1,0x0e8f1009,0x08100003,0x09258888,0x289b0044,0x054c0e5f})
        assert(knownProduct(k));
    for (auto k : {0x045e028e,0x045e02ea,0x00790006,0x08100001,0x0e6f1314,0x0f0d0086,0x057e2009})
        assert(!knownProduct(k));
    assert(!directProduct(nullptr));
    for (auto bad : {"","0","09cc054c-","09cc054c-0000-0000-0000-000000000000","ZZZZ054C-"})
        assert(!directProduct(bad));
    forcePS.parse(L" 0079:0006,0810:0001,abcd:abcd,FFFF:FFFF,0000:1234,0079:0006X,0x79:1111");
    assert(forcePS.count==3 && directStyle(0x00790006) && directStyle(0x08100001));
    forceOriginal.parse(L"0079:0006,054c:0ce6");
    assert(!directStyle(0x00790006) && !directStyle(0x054c0ce6));
    std::puts("Catalog, invalid GUIDs, adapters, conflicts and manual overrides passed");
    auto lib=LoadLibraryW(L"d3dx9_43.dll");
    assert(lib);
    std::vector<BYTE> image(0x1388000);
    game=image.data();
    field<Load>(0x1710d18)=reinterpret_cast<Load>(GetProcAddress(lib,"D3DXCreateTextureFromFileInMemoryEx"));
    initPrompts(game,L".\\ps-test.ini");
    assert(load && copySurface && filterTexture && shaProvider);
    auto& current = field<DWORD>(0xc06f44);
    assert(!psControllerText(5, false));
    current=2;
    slotMode[1]=Mode::PlayStation;
    slotMode[2]=Mode::Original;
    selectSlot(1,0); assert(psActive());
    selectSlot(2,13); assert(!psActive());
    selectSlot(3,13); assert(psActive());
    selectSlot(0,2); assert(!psActive());
    slotMode[1]=slotMode[2]=Mode::Auto;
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
        std::strcpy(&field<char>(0xc66c38),"05C4054C-0000-0000-0000-504944564944");
        promptDirectPad();
        assert(current==3 && psActive() && psControllerText(5,false));
        std::strcpy(&field<char>(0xc66c38),"028E045E-0000-0000-0000-504944564944");
        promptDirectPad();
        assert(!psActive() && !psControllerText(5,false));
    }
    std::puts("40000 PlayStation to Xbox cycles passed");
    for (auto code : {"55","81","82","83","84"}) {
        std::string legend = std::string("OK ^9175")+code+"^ EXIT ^917556^";
        for (unsigned d : {0u,1u,2u,3u}) {
            current = d;
            auto text = promptFooter(legend.c_str());
            assert(!std::strcmp(text,d<2 ? legend.c_str() : "OK ^917543^ EXIT ^917545^"));
            assert(!std::strcmp(promptFooter("^917539^^917538^ ^917585^"),
                   d<2 ? "^917539^^917538^ ^917585^" : "^917539^^917538^ ^917545^"));
        }
    }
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
    {
        Com<IDirect3DTexture9> unrelated;
        assert(SUCCEEDED(device->CreateTexture(2048,768,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&unrelated.p,nullptr)));
        D3DLOCKED_RECT blank{};
        assert(SUCCEEDED(unrelated->LockRect(0,&blank,nullptr,0)));
        std::memset(blank.pBits,0,blank.Pitch*768);
        unrelated->UnlockRect(0);
        current=2;
        selectSlot(0,5);
        assert(promptSelect(unrelated.p)==unrelated.p);
    }
    unsigned tested=0, diagrams=0;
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
        std::strcpy(&field<char>(0xc66c38),"0CE6054C-0000-0000-0000-504944564944");
        promptDirectPad();
        auto* alt=static_cast<IDirect3DTexture9*>(promptSelect(src.p));
        if (alt==src.p){std::printf("Failed: %s\n",path.c_str());return 2;}
        assert(alt->GetLevelCount()==src->GetLevelCount());
        assert(SUCCEEDED(device->SetTexture(0,alt)));
        const bool diagram = t.width==1280 && (t.height==1635 || t.height==1636);
        if (diagram) ++diagrams;
        input=0;assert(promptSelect(src.p)==(diagram ? alt : src.p));
        input=1;assert(promptSelect(src.p)==(diagram ? alt : src.p));
        input=2;selectSlot(1,3);assert(promptSelect(src.p)==src.p);
        selectSlot(0,13);assert(promptSelect(src.p)==alt);
        assert(SUCCEEDED(device->SetTexture(0,nullptr)));
        if (t.width==2048 && t.height==768) {
            Com<IDirect3DTexture9> decoded;
            assert(SUCCEEDED(load(device.p,bytes.data(),t.size,UINT(-2),UINT(-2),1,0,D3DFMT_A8R8G8B8,
                    D3DPOOL_MANAGED,1,1,0,nullptr,nullptr,&decoded.p)));
            auto* replacement=promptSelect(decoded.p);
            assert(replacement!=decoded.p);
            assert(promptSelect(decoded.p)==replacement);
            selectSlot(0,2);
            assert(promptSelect(decoded.p)==decoded.p);
            selectSlot(0,5);
            assert(promptSelect(decoded.p)==replacement);
        }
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
    assert(diagrams == 8);
    std::printf("D3D9 textures checked: %u of %u\n",tested,static_cast<unsigned>(std::size(targets)));
    return tested==std::size(targets)?0:3;
}
