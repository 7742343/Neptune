#include "frame_producer_binding.hpp"
#include "business_owner.hpp"
#include <stdexcept>
namespace neptune::business_owner {
void FrameProducer::bind(render_runtime::Boundaries& boundary) noexcept {
    boundary.user=this;boundary.produce54a28=produce;
}
void FrameProducer::produce(void* context){
    auto& self=*static_cast<FrameProducer*>(context);
    const auto route=self.assembly_.advance_frame(self.scratch_,self.inputs_);
    // A removed remote producer must never be represented as a successful
    // completed local frame. Both legitimate local exits already submit once;
    // peripheral_cleaned also clears active and signals the shared event.
    if(route==FrameRoute::remote_owner_requires_teardown)
        throw std::logic_error("remote sharing owner present in local frame producer");
}
void FrameDispatch::bind(render_runtime::Boundaries& boundary)noexcept{
    boundary.user=this;boundary.produce54a28=produce;
}
FrameDispatch::Selection::Selection(FrameDispatch& owner):owner_(owner),lock_(owner.mutex_){
    if(owner_.active_.load(std::memory_order_seq_cst))
        throw std::logic_error("target selection requires actual inactive publication");
}
void FrameDispatch::Selection::select(FrameProducer* target){
    if(owner_.active_.load(std::memory_order_seq_cst))
        throw std::logic_error("cannot replace an active target producer");
    owner_.target_=target;
}
void FrameDispatch::produce(void* context){
    auto& self=*static_cast<FrameDispatch*>(context);
    const std::lock_guard<std::mutex> guard(self.mutex_);
    auto* target=self.target_;
    if(!target)throw std::logic_error("business frame requested without a selected target producer");
    FrameProducer::produce(target);
}
}
