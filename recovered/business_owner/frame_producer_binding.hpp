#pragma once
#include "frame_pipeline.hpp"
#include "../render_runtime/render_runtime.hpp"
#include <mutex>
namespace neptune::business_owner {
class Assembly;
// Stable owner of the real54A28 callback and its frame-local scratch. Renderer
// mode switches stop/join the existing producer before using this on another
// thread. This adapter neither creates a worker nor substitutes a business path.
class FrameProducer {
    Assembly& assembly_;
    FrameInputs inputs_;
    FrameScratch scratch_{};
public:
    FrameProducer(Assembly& assembly,FrameInputs inputs):assembly_(assembly),inputs_(inputs){}
    FrameProducer(const FrameProducer&)=delete;
    FrameProducer& operator=(const FrameProducer&)=delete;
    FrameProducer(FrameProducer&&)=delete;
    FrameProducer& operator=(FrameProducer&&)=delete;
    void bind(render_runtime::Boundaries&) noexcept;
    static void produce(void*);
};
// The original window starts before a target exists. This stable dispatch
// binds the real target producer later; an unexpected unbound call is an
// error, never an empty/successful business frame. The original cleanup event
// is signalled BEFORE the callback returns. Selection therefore holds the same
// mutex as the complete callback, not just an atomic pointer publication.
class FrameDispatch {
    std::atomic<std::uint8_t>& active_;
    std::mutex mutex_;
    FrameProducer* target_=nullptr;
public:
    explicit FrameDispatch(std::atomic<std::uint8_t>& active):active_(active){}
    class Selection {
        friend class FrameDispatch;
        FrameDispatch& owner_;
        std::unique_lock<std::mutex> lock_;
        explicit Selection(FrameDispatch&);
    public:
        Selection(const Selection&)=delete;
        Selection& operator=(const Selection&)=delete;
        // Bind before the actual activation tail publishes active=1. Keep
        // this guard alive throughout target retirement/preparation/start.
        void select(FrameProducer*);
    };
    // Caller: startup/main thread only, after actual inactive publication.
    // An active target is an error, not an instruction to fake its shutdown.
    Selection quiesce(){return Selection(*this);}
    void bind(render_runtime::Boundaries&)noexcept;
    static void produce(void*);
};
}
