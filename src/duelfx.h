#pragma once
#include "types.h"
namespace duelfx {
struct Options {
    int npcRecoveryMs=1600,playerRecoveryMs=1050;
    bool playerRagdoll=true;
    int punchSize=100,punchVolume=85,dustVolume=85,dragRadius=7,dragLength=18,chain=5,sites=5,lifetime=30,quality=1;
    bool launch=true,dive=true,charge=false,clap=false,wind=true,hover=true,duelBeam=true,physics=true,guard=true;
};
inline Options opt;
inline bool blocking=false,perfect=false,spent=false;
inline double now=0;
inline float tumble=0,heat=0;
void tick(double,float);
void reset();
void wake(const Ped&,Vector3,Vector3,float,float,double);
void collision(Vector3,Vector3,float,double,bool);
void dustSound(Vector3,float,bool stream=false,bool localAudio=false);
void flashAt(Vector3,float);
int menu();
}
