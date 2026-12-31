#pragma once
#include "types.h"
namespace supers {
inline constexpr int capacity=10;
bool hasRivals();
int battleMenu();
bool spectator();
void finishBeams();
bool clash(const Ped&,Vector3,Vector3*);
Ped focus();
Ped selectRival(Vector3 cam, Vector3 dir);

bool ally(const Entity&);
bool special(const Entity&);
void throwHeld(const Ped&,Vector3);
bool hit(const Entity&,float,Vector3 push={});
int buildMenu();
void tick(double,float);
void draw();
void reset();
}
namespace planeride { bool controlling(const Ped&); }
namespace hero { void takeoffWave(Vector3,int,float power=0); void npcProps(Vector3,const Ped&); void npcVehicle(const Entity&,float,bool); void npcLaser(const Ped&,const Ped&,Vector3); void npcLegs(const Ped&,const Ped&); }
namespace rfly { void npcImpact(Vector3); bool knocked(const Ped&); }
namespace laser { void npcBeam(int,Vector3,Vector3,Vector3,bool,bool green=false); }
