#pragma once
// V3 and the cloth vector operations are declared by cloth.h.
static V3 clothVelocity68(V3 previous,V3 delta,float dt,V3& pull){
    if(!(dt>=.0008f && dt<=.3f) || !std::isfinite(len(delta)))return {};
    const float distance=len(delta);
    if(distance>160.f || distance>2500.f*dt)return {};
    const V3 next=previous+(delta*(1/dt)-previous)*(1-expf(-dt/.06f));
    pull=(next-previous)*(1/dt);return next;
}
