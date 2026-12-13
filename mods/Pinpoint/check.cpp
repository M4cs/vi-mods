#define PINPOINT_TEST
#include "plugin.cpp"
#include <iostream>
#include <thread>

#define REQUIRE(x) do { if (!(x)) { std::cerr << "Failed at line " << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int wmain(int argc, wchar_t** argv) {
    using namespace pinpoint;
    Pick road{1,2,3,true};
    Point good{900,-1475,8,0};
    Pending p{road,good,400};
    REQUIRE(choose(p,road,good,490)==Result::native);
    REQUIRE(choose(p,road,{901,-1477,24,0},500)==Result::native);
    REQUIRE(choose(p,road,{},490)==Result::missing);
    REQUIRE(choose(p,road,{NAN,1,100,0},500)==Result::missing);
    REQUIRE(choose(p,road,{-30,21,3,0},490)==Result::stale);
    REQUIRE(choose(p,road,{},1650)==Result::pass);
    for(Pick other : {Pick{1,2,3,false}, Pick{0,2,3,true}, Pick{1,3,3,true}, Pick{1,2,4,true}}) {
        REQUIRE(choose(p,other,{},490)==Result::pass);
        REQUIRE(choose({other,good,400},road,{},490)==Result::pass);
    }
    REQUIRE(choose({road,{},400},road,{},490)==Result::pass);
    REQUIRE(choose({road,{NAN,7,0,0},400},road,{},490)==Result::pass);
    // A simulated three-slot GPU ring returns the previous occupant. Each new
    // point must pick the new location immediately, including a warm ring.
    Point ring[3]{};
    for(int i=0; i<8; i++) {
        Point clicked{float(100+i*200),-255,12,0};
        Pick event{1,2,uint32_t(i),true};
        store({event,clicked,400});
        auto first=take();
        auto decision=choose(first,event,ring[i%3],480);
        REQUIRE(decision==(i<3 ? Result::missing : Result::stale));
        REQUIRE(first.projected.x==clicked.x);
        REQUIRE(choose(take(),event,ring[i%3],490)==Result::pass);
        ring[i%3]=clicked;
    }
    store(p);
    std::thread later([&]{store({{1,2,4,true},good,450});});
    later.join();
    REQUIRE(choose(take(),road,{},490)==Result::pass);
    REQUIRE(!profileOK(0));
    if (argc==2) {
        // SEC_IMAGE_NO_EXECUTE maps an on-disk image as data. Never run the game.
        HANDLE file=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
        REQUIRE(file!=INVALID_HANDLE_VALUE);
        HANDLE map=CreateFileMappingW(file,nullptr,PAGE_READONLY|SEC_IMAGE_NO_EXECUTE,0,0,nullptr);
        REQUIRE(map!=nullptr);
        auto view=MapViewOfFile(map,FILE_MAP_READ,0,0,0);
        REQUIRE(view);
        auto b=reinterpret_cast<Address>(view);
        auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(b+field<LONG>(b,0x3c));
        REQUIRE(nt->OptionalHeader.SizeOfImage==184995840 && nt->FileHeader.TimeDateStamp==0x6af783d4);
        REQUIRE(profileOK(b));
        REQUIRE(!profileOK(b+1));
        UnmapViewOfFile(view);
        CloseHandle(map);
        CloseHandle(file);
        std::cout << "Scarlett map profile matches, displaced address rejected.\n";
    }
    std::cout << "Map pick tests passed.\n";
    return 0;
}
