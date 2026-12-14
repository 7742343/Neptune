#include "../vmm_discovery/target_candidate.hpp"
extern "C" __declspec(dllexport) unsigned target_candidate_probe(
    unsigned which,std::uint64_t a,std::uint64_t b,const char* name){
    using namespace neptune::vmm_discovery;
    switch(which){
    case 0:return target_flags_match(static_cast<std::uint32_t>(a));
    case 1:return target_name_match(name);
    case 2:return target_working_set_sufficient(a);
    case 3:return target_image_base_valid(a);
    case 4:return target_replaces_previous(a,b);
    default:return 2;
    }
}
