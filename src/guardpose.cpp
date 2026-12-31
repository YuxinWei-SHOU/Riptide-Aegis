#include "supers.h"
#define POSE_SQUAD
#define POSE_SECOND
#define flightpose guardpose
#include "flightpose.cpp"
#undef flightpose
namespace supers {
bool squadPose(int slot,const Ped& p,const rflight::Body* b,double tilt,double bank,rfight::Rig* rig) {
    if(slot<0 || slot>=capacity)return false;
    guardpose::Selected select(slot);
    if (!b) {guardpose::end();return false;}
    guardpose::Fit fit{};
    if (!guardpose::show(p,*b,tilt,bank,1.f,&fit)) return false;
    if (rig) guardpose::rig(p,rig);
    return true;
}
}
