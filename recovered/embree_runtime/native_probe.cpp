// Run only in verified EB2, using the original package's unchanged Embree DLL.
#include "embree_runtime.hpp"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
namespace E=neptune::embree_runtime;
namespace G=neptune::business_read_cycle::geometry;
int main(int argc,char** argv){
    char host[256]{};DWORD n=sizeof(host);
    if(!GetComputerNameA(host,&n)||std::strcmp(host,"PC-20260922EB2"))return 90;
    if(argc!=3)return 91;
    unsigned checks=0;bool pass=true;
    const auto check=[&](bool ok){++checks;pass=pass&&ok;};
    G::Intersect intersect=nullptr;G::OcclusionApi occluded{};
    check(!E::bind_queries(intersect,occluded)&&intersect==nullptr&&occluded.one==nullptr);
    const auto missing=E::load_checked("D:\\Cases\\neptune-no-such-embree-directory");
    check(!missing.ready&&missing.module==nullptr&&missing.error!=0&&!E::ready());
    const auto result=E::load_checked(argv[1]);
    if(!result.ready){std::printf("load failed error=%lu missing=%s\n",result.error,result.missing?result.missing:"");return 2;}
    check(result.resolved==115&&E::ready());
    std::ostringstream exported;exported<<'[';
    for(std::size_t i=0;i<E::export_count;++i){
        const auto& d=E::descriptors()[i];const auto value=E::exports().addresses[i];
        check(value==reinterpret_cast<std::uintptr_t>(GetProcAddress(result.module,d.name))&&value!=0);
        if(i)exported<<',';
        exported<<"{\"name\":\""<<d.name<<"\",\"slot\":"<<d.original_slot<<",\"address\":"<<value<<'}';
    }
    exported<<']';
    check(E::bind_queries(intersect,occluded)&&intersect&&occluded.one&&occluded.four&&occluded.eight&&occluded.sixteen);
    auto* device=E::exports().get<E::NewDevice>(E::Export::rtcNewDevice)(nullptr);
    check(device!=nullptr);if(!device)return 3;
    G::ScenePair scenes{};
    for(auto& scene:scenes.scenes){scene=E::exports().get<E::NewScene>(E::Export::rtcNewScene)(device);check(scene!=nullptr);if(!scene)return 4;E::exports().get<E::CommitScene>(E::Export::rtcCommitScene)(scene);}
    const float start[3]{0,0,0},end[3]{1,2,3};const std::array<float,3> origin{};
    for(bool second:{false,true}){
        G::RayHit ray{};G::raycast(start,end,ray,second,scenes,intersect,origin);
        check(ray.words[18]==0xffffffffu&&ray.words[19]==0xffffffffu);
        G::occlude_one(start,end,ray,second,scenes,occluded.one,origin);
        check(ray.words[8]==0x3f800000&&ray.words[19]==0xffffffffu);
    }
    G::Publication publication{};publication.enabled=publication.ready=1;std::uint8_t world_valid=1;
    G::OcclusionContext context{publication,world_valid,scenes,occluded};
    std::array<float,3*32> points{};for(unsigned i=0;i<32;++i){points[i*3]=float(i+1);points[i*3+1]=2;points[i*3+2]=3;}
    for(const std::int8_t count:{1,2,4,5,8,9,16,17,32})check(G::occlusion_mask(start,points.data(),count,context)==0);
    check(E::exports().get<E::DeviceError>(E::Export::rtcGetDeviceError)(device)==0);
    for(auto* scene:scenes.scenes)E::exports().get<E::Release>(E::Export::rtcReleaseScene)(scene);
    E::exports().get<E::Release>(E::Export::rtcReleaseDevice)(device);
    std::ostringstream report;
    report<<"{\"scope\":\"original DLL loader and actual empty-scene scalar/packet query consumers; not full application or game\",\"checks\":"<<checks<<",\"pass\":"<<(pass?"true":"false")<<",\"resolved\":"<<result.resolved<<",\"exports\":"<<exported.str()<<"}\n";
    std::ofstream(argv[2])<<report.str();std::printf("checks=%u resolved=%u pass=%s\n",checks,result.resolved,pass?"true":"false");return pass?0:1;
}
