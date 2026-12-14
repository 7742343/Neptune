#include "ui_interaction.hpp"
#include <smmintrin.h>
namespace neptune::ui::interaction {
namespace {std::int32_t trunc(float n){return _mm_cvttss_si32(_mm_set_ss(n));}}
std::int16_t radio_hit(const Radio& v,Point p,const Theme& t){
    const float bottom=t.row_height*2.0f+v.node.position.y,top=v.node.position.y+t.row_height;
    const float x=v.node.position.x,padding=t.line_height*1.2f,first=x+padding;
    if(x<=p.x&&p.x<=first+v.first_width&&top<=p.y&&p.y<=bottom)return 0;
    if(!v.horizontal){
        if(x<=p.x&&p.x<=first+v.second_width&&top+t.row_height<=p.y&&p.y<=bottom+t.row_height)return 1;
        if(v.third&&x<=p.x&&p.x<=first+v.third_width&&top+t.row_height+t.row_height<=p.y&&p.y<=bottom+t.row_height+t.row_height)return 2;
    }else if(!v.third){
        const float right=x+v.node.size.x;if((right-v.second_width)-padding<=p.x&&p.x<=right&&top<=p.y&&p.y<=bottom)return 1;
    }else{
        const float center=v.node.size.x*0.5f+x,half=(padding+v.second_width)*0.5f;
        if(center-half<=p.x&&p.x<=center+half&&top<=p.y&&p.y<=bottom)return 1;
        const float right=x+v.node.size.x;if((right-v.third_width)-padding<=p.x&&p.x<=right&&top<=p.y&&p.y<=bottom)return 2;
    }
    return -1;
}
std::int32_t tabs_hit(const Tabs& v,Point p){
    for(int i=0;i<v.count;++i)if(v.node.position.x+v.begin[i].x<=p.x&&p.x<=v.node.position.x+v.end[i].x&&v.node.position.y+v.begin[i].y<=p.y&&p.y<=v.node.position.y+v.end[i].y)return i;
    return -1;
}
bool key_hit(const KeyBind& v,Point p,const Theme& t){return (v.node.size.x-t.line_height*4.8f)+v.node.position.x<=p.x&&p.x<=v.node.position.x+v.node.size.x&&v.node.position.y-(t.row_height-t.line_height)*0.5f<=p.y&&p.y<=v.node.position.y+v.node.size.y;}
bool window_drag_hit(const Window& v,Point p,const Theme& t){
    const auto& n=v.node;const float bottom=n.position.y+n.size.y;
    return n.position.x<=p.x&&((n.position.y<=p.y&&p.x<n.position.x+n.size.x&&p.y<n.position.y+1.0f+t.row_height)||((bottom-1.0f)-t.row_height<=p.y&&p.x<n.position.x+n.size.x&&p.y<bottom));
}
std::int32_t color_hit(const ColorSelect& v,Point p,const Theme& t){
    const float cell=t.line_height*2.2f,right=v.node.size.x+v.node.position.x,top=v.node.position.y;
    const bool anchor=(v.node.size.x-cell)+v.node.position.x<=p.x&&p.x<=v.node.position.x+v.node.size.x&&top+0.0f<=p.y&&p.y<=top+v.node.size.y;
    if(!v.opening&&!v.pending)return anchor?-1:-3;
    const float left=right-(v.overflow_x?cell*10.0f:cell);
    const float grid_top=v.overflow_y?top-t.line_height*10.0f:top+t.line_height;
    if(anchor)return -1;
    for(int row=0;row<10;++row)for(int col=0;col<10;++col)if(float(col)*cell+left<=p.x&&p.x<=float(col+1)*cell+left&&float(row)*t.line_height+grid_top<=p.y&&p.y<=float(row+1)*t.line_height+grid_top)return col+row*10;
    float y0=top,y1=t.line_height*10.0f+grid_top,x1=cell*10.0f+left;
    if(v.overflow_x)x1=right;
    if(v.overflow_y){y1=top+t.line_height;y0=grid_top;}
    return left<=p.x&&p.x<=x1&&y0<=p.y&&p.y<=y1?-2:-3;
}
std::int16_t dropdown_hit(const Dropdown& v,Point p,bool remote,const Theme& t){
    const bool anchor=v.begin.x<=p.x&&p.x<=v.end.x&&v.begin.y<=p.y&&p.y<=v.end.y;
    if(!v.opening&&!v.pending)return anchor?-1:-3;
    if(anchor)return -1;
    const auto& popup=remote?v.owner->hovered_popup:v.owner->pressed_popup;
    const auto rows=popup.rows,cols=popup.columns,last=popup.last_rows,count=*v.count;
    if(rows<=0||cols<=0||count<=0)return -3;
    const float first_y=v.begin.y+t.row_height,bottom=float(rows)*t.row_height+first_y,other_y=bottom-float(last)*t.row_height;
    if(!(v.begin.x<=p.x))return -3;
    const auto col=static_cast<std::int16_t>(trunc((p.x-v.begin.x)/v.width));
    if(!(col<cols))return -3;
    const float top=other_y<=v.begin.y?other_y:v.begin.y;
    if(!(top<=p.y&&p.y<bottom))return -3;
    if(!col){
        if(first_y<=p.y){const auto row=static_cast<std::int16_t>(trunc((p.y-first_y)/t.row_height));if(row>=rows)return -3;if(row<count)return row;}
    }else{
        if(last<1)return -3;
        if(other_y<=p.y){const auto row=trunc((p.y-other_y)/t.row_height);const auto choice=static_cast<std::int16_t>(static_cast<std::int16_t>(row)+(col-1)*last+rows);return choice<count?choice:-2;}
    }
    return -2;
}
}
