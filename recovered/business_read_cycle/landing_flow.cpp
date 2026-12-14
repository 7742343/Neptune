#include "landing_flow.hpp"
#include <bit>
namespace neptune::business_read_cycle {
void landing_flow(LandingPoint& raised,const LandingPoint& unraised,const LandingPoint& origin,
    std::uint32_t color,float& best_score,LandingFlowContext& c){
    constexpr auto radians=std::bit_cast<float>(0x3c8efa35u);
    c.solution.pitch=0; //63E5E, shared by both branches and subsequent controls.
    if(c.detailed){
        const LandingEvaluationParameters evaluation{origin,.25f,.5f,1.f,radians,10.f,30.f,150.f,200.f};
        const LandingRankParameters ranking{1.f,.8f,.25f,std::bit_cast<float>(0x7f7fffffu)};
        select_landing_candidates(c.candidates,raised,unraised,500.f,evaluation,best_score,ranking,c.hit,c.occlusion);
        const LandingChartParameters chart{.35f,.5f,1.5f,.6f,2.f};
        draw_landing_chart(c.chart,c.solution,c.candidates,c.projection.metrics,chart,c.writer);
        const LandingLabelParameters labels{2.f,radians,100.f,.5f,.8f,.3f,1.5f};
        draw_landing_labels(c.labels,c.chart,c.solution,c.candidates,c.selection,c.retained_kind,
            c.language,color,c.projection.metrics,labels,c.fonts,c.writer);
    }else{
        const LandingSimpleParameters parameters{origin,1.f,.25f,.5f,2.f,radians,100.f,1.2f,8.f};
        LandingSimpleContext context{c.solution,c.selection,c.projection,c.language,c.last_message,c.writer};
        draw_simple_landing(raised,color,parameters,context);
    }
    const LandingHelpParameters help{1.2f,5.f,.5f,.8f,.3f,1.5f};
    draw_landing_help(c.retained_kind,c.detailed,c.language,help,c.projection.metrics,c.last_message,c.fonts,c.writer);
}
}
