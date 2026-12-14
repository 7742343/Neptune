// EB2-only live-owner binding regression; not an application or DMA emulator.
#include "projection_binding.hpp"
#include <cstdio>
#include <cstring>
#include <limits>

int main(){
    using namespace neptune;
    char host[256]{};DWORD length=sizeof(host);
    if(!GetComputerNameA(host,&length)||std::strcmp(host,"PC-20260922EB2"))return 90;
    frame_results::Outputs camera{};
    business_read_cycle::ProjectionState projection{};
    render_metrics::State metrics{};
    projection.matrix[0]=projection.matrix[5]=projection.matrix[10]=projection.matrix[15]=1;
    projection.x_scale=200;projection.y_scale=100;
    metrics.width=800;metrics.height=600;metrics.half_width=400;metrics.half_height=300;
    business_owner::ProjectionBinding binding{camera,projection,metrics};
    unsigned checks=0;bool pass=true;
    const auto check=[&](bool ok){++checks;pass=pass&&ok;};
    check(&binding.camera==&camera&&&binding.projection==&projection&&&binding.metrics==&metrics);
    float point[3]{2,3,10};draw::Point out{};
    business_owner::ProjectionBinding::project(&binding,point,out);check(out.x==440&&out.y==270);
    float position[3]{1,1,0};std::memcpy(camera.position.data(),position,12);
    business_owner::ProjectionBinding::project(&binding,point,out);check(out.x==420&&out.y==280);
    projection.x_scale=400;metrics.half_width=500;
    business_owner::ProjectionBinding::project(&binding,point,out);check(out.x==540&&out.y==280);
    point[2]=-1;business_owner::ProjectionBinding::project(&binding,point,out);check(out.x==0&&out.y==0);
    point[2]=std::numeric_limits<float>::quiet_NaN();out={11,12};
    business_owner::ProjectionBinding::project(&binding,point,out);check(out.x==0&&out.y==0);
    std::printf("{\"scope\":\"canonical live-owner 7DB4 projection binding, not whole application\",\"checks\":%u,\"pass\":%s}\n",checks,pass?"true":"false");
    return pass?0:1;
}
