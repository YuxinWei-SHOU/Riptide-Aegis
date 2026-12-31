#pragma once
#include "aegis_model.h"
namespace aegis {
void recover();
void stop();
void tick(double now,float dt,bool blocked,bool poseFree);
bool snapshot(Pose& p);
int menu();
}
