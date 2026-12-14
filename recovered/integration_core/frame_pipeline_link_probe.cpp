//Test-only link closure. Does not execute the target or call a fake business body.
#include "../business_owner/business_owner.hpp"
#include <iostream>
using Entry=neptune::business_owner::FrameRoute(neptune::business_owner::Assembly::*)(neptune::business_owner::FrameScratch&,const neptune::business_owner::FrameInputs&);
volatile Entry linked_entry=&neptune::business_owner::Assembly::advance_frame;
int main(){std::cout<<"{\"linked_frame_entry\":"<<(linked_entry?"true":"false")<<",\"whole_application\":false}\n";return linked_entry?0:1;}
