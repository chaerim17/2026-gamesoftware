#pragma once
namespace CaveEntranceResources {
constexpr unsigned First=3180;
constexpr float Scale=0.56329640f;
constexpr float MinX=-5.8f,MinY=-4.8f,MaxX=5.8f,MaxY=1.8f;
struct Box {float x,y,hx,hy;};
constexpr Box RockBoxes[]={{0,-2.3f,5.3f,2.1f},{-3.7f,.6f,1.6f,1.2f},{3.7f,.6f,1.6f,1.2f}};
}
