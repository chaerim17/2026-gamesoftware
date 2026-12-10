#pragma once
namespace PatrolRouteResources
{
struct Box {float x,y,hx,hy,angle;};
constexpr Box Collisions[]={{-0.00000000f,-0.28000000f,1.14999998f,0.31000000f,3.14159265f},{-0.38000000f,0.80000001f,0.97500002f,0.47999999f,3.14159265f}};
struct Span {unsigned first,count;};
constexpr Span Spans[]={{0,0},{0,0},{0,2},{2,0}};
struct Bounds {float left,top,right,bottom;};
constexpr Bounds Footprints[]={{-0.68136370f,-0.85000002f,0.74100608f,0.81907362f},{-0.63694048f,-0.56999999f,0.47372088f,0.53907359f},{-1.33678555f,-0.59981501f,1.11500001f,1.24999988f},{-0.92536664f,-0.33580640f,0.80657405f,0.69536662f}};
constexpr unsigned First[]={2631,2633,2635,2637};
constexpr float Scales[]={1.00000000f,1.00000000f,0.83298198f,1.00000000f};
struct Point {float x,y;};
constexpr Point Clearance_Left={2.50000000f,0.00000000f};
constexpr Point Clearance_Right={-2.50000000f,0.00000000f};
}
