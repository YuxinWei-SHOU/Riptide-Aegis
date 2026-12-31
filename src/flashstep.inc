// Player-only stride, driven by wall time. Never scale velocity by 1/worldSpeed:
// the engine may accumulate several slow ticks, and a leftover impulse would launch the player.
namespace {
struct Stride {
    Ped ped;
    Vector3 last{};
    float speed=0, phase=0, blend=0, gait=0;
    bool posed=false;
} stepper;
void releaseStep(bool releasePose) {
    if (stepper.posed && releasePose) {
        flightpose::carry(0,0,0);
        flightpose::end();
    }
    stepper=Stride{};
}
bool groundAction(const Ped& p) {
    return (PED::IS_PED_HUMAN(p)&0xff) && (PED::IS_PED_ON_FOOT(p)&0xff) &&
        !(ENTITY::IS_ENTITY_DEAD(p)&0xff) && !(PED::IS_PED_RAGDOLL(p)&0xff) &&
        !ENTITY::IS_ENTITY_IN_AIR(p) && !PED::IS_PED_FALLING(p) && !PED::IS_PED_JUMPING(p) &&
        !PED::IS_PED_CLIMBING(p) && !PED::IS_PED_VAULTING(p) && !PED::IS_PED_SWIMMING(p) &&
        !PED::IS_PED_DIVING(p) && !TASK::IS_PED_GETTING_UP(p) && !PED::IS_PED_GETTING_INTO_A_VEHICLE(p) &&
        !PED::IS_PED_ON_VEHICLE(p,FALSE) && !PED::IS_PED_USING_ANY_SCENARIO(p,FALSE) &&
        !PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(p,FALSE);
}
bool stepClear(const Ped& me, Vector3 from, Vector3 dir, float gap, float h) {
    for (float up : {.46f,1.25f}) {
        const Vector3 a=v3(from.x,from.y,h+up);
        Vector3 hit{},normal{};
        if (game::rayHit(a,add(a,mul(dir,gap+.32f)),1|2|4|8|16,me,nullptr,&hit,&normal) && normal.z<.62f) return false;
    }
    return true;
}
// One stride, starting at heel contact. Separate support, toe-off, recovery
// and placement so the knee bends behind the body before the thigh swings.
struct LegKey { double hip,knee,pitch; };
LegKey legAt(double cycle,double run) {
    static constexpr LegKey walk[12]={
        {24,6,-9},{22,14,-1},{15,14,0},{5,9,0},{-4,6,0},{-10,8,4},
        {-12,15,17},{-5,36,35},{10,57,29},{24,52,13},{29,31,2},{28,12,-5}};
    static constexpr LegKey jog[12]={
        {32,22,-4},{25,36,0},{8,31,5},{-11,20,23},{-15,37,43},{-2,70,54},
        {20,91,49},{41,94,37},{52,83,23},{54,64,11},{50,39,0},{42,17,-8}};
    const double pos=12*(cycle-std::floor(cycle)),u=pos-std::floor(pos);
    const int frame=int(pos);
    auto curve=[&](double LegKey::*field) {
        auto at=[&](int k) {
            const int n=(frame+k+12)%12;
            return rflight::mixd(walk[n].*field,jog[n].*field,run);
        };
        const double a=at(-1),b=at(0),c=at(1),d=at(2);
        return b+.5*u*((c-a)+u*((2*a-5*b+4*c-d)+u*(3*(b-c)+d-a)));
    };
    return {curve(&LegKey::hip),curve(&LegKey::knee),curve(&LegKey::pitch)};
}
void stridePose(float phase,float run,rflight::Body& body) {
    using namespace rflight;
    double j[rflight::kJoints];
    std::copy_n(kPose[p_stand],rflight::kJoints,j);
    const double cycle=phase/6.283185307179586,lead=std::cos(phase),shift=std::sin(phase);
    j[j_pelvisYaw]=-(4.+2.*run)*lead;
    j[j_pelvisRoll]=(2.3-1.1*run)*shift;
    j[j_bend]=2.+8.*run+.7*std::sin(2.*phase);
    j[j_twist]=(8.+6.*run)*lead;
    j[j_side]=-j[j_pelvisRoll]*.8;
    j[j_headPitch]=-j[j_bend]*.86;
    j[j_headYaw]=-(j[j_twist]+j[j_pelvisYaw])*.8;
    for(int i=0;i<2;++i) {
        double* a=j+i*(j_Rraise-j_Lraise);
        const double side=i?-1.:1.,s=side*std::cos(phase-.12);
        const auto leg=legAt(cycle+.5*i,run);
        a[j_Lhip]=leg.hip;
        a[j_Lknee]=leg.knee;
        a[j_LkneeOut]=2.;
        a[j_Lout]=1.5;
        // Level sole during support. Roll through the toe as the heel lifts.
        const double roll=std::min(1.,std::fabs(leg.pitch)/10.);
        a[j_Lflat]=1.-roll;
        a[j_Lpoint]=leg.hip-leg.knee+(roll>1e-6 ? leg.pitch/roll : 0.);
        // Zero swing azimuth puts the arc along travel. The stand pose uses
        // 78 degrees, which swings a negative raise through the rib cage.
        a[j_Lswing]=0.;
        a[j_Lspread]=6.+3.*run;
        a[j_Lraise]=-5.-6.*run-(16.+24.*run)*s;
        a[j_LelbowOut]=7.+5.*run;
        a[j_Lelbow]=17.+57.*run-(4.+8.*run)*s;
        a[j_Lreach]=-s*(1.2+1.8*run);
        a[j_Lfist]=.23+.28*run;
    }
    rflight::solve(j,body);
}
} // namespace
void realtimeStep(const Ped& me,float dt,float stand,bool blocked,bool flying) {
    const bool owns=flying || g_phase!=Phase::Off;
    if (!flash::clock.active || !flash::clock.realtime || owns || blocked || dt<=0 ||
        freecam::active() || noclip::active() || teleport::busy() || !groundAction(me))
        return releaseStep(!owns);
    const In in=readInput(false);
    const float strength=std::min(1.f,std::hypot(in.x,in.y));
    if (strength<.12f) return releaseStep(true);
    dt=std::min(dt,.05f);
    const Vector3 at=game::coords(me);
    if (!(stepper.ped==me) || len(sub(at,stepper.last))>2.f) {
        releaseStep(true);
        stepper.ped=me;
        stepper.last=at;
    }
    const bool sprint=PAD::IS_CONTROL_PRESSED(0,util::joaat("INPUT_SPRINT")) || ui::keyDown(VK_SHIFT) || ui::keyDown(VK_LSHIFT) || ui::keyDown(VK_RSHIFT) || TASK::IS_PED_SPRINTING(me);
    const bool jog=TASK::IS_PED_RUNNING(me);
    const float base=sprint ? 7.f : jog ? 4.5f : 1.6f;
    const float speed=base*superhuman::groundMultiplier()*strength;
    const float yaw=rad(CAM::GET_GAMEPLAY_CAM_ROT(2).z)+std::atan2(-in.x,in.y);
    const Vector3 dir=way(yaw), moved=sub(at,stepper.last);
    stepper.speed+=(speed-stepper.speed)*(1.f-std::exp(-18.f*dt));
    // Only add the distance missing from the native walking task this frame.
    const float gap=std::max(0.f,stepper.speed*dt-std::max(0.f,moved.x*dir.x+moved.y*dir.y));
    float floor=at.z-stand;
    if (gap>.0001f) {
        if (!stepClear(me,at,dir,gap,floor)) return releaseStep(true);
        Vector3 dest=add(at,mul(dir,gap));
        float z=0;
        if (!floorAt(me,dest.x,dest.y,floor,&z) || z-floor>.42f || floor-z>.55f) return releaseStep(true);
        dest.z=z+stand;
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me,dest,FALSE,FALSE,FALSE,0.f);
        stepper.last=dest;
    } else stepper.last=at;
    // Keep native upper-body actions out of the full-body gait solver.
    if (!features::bareHanded(me) || PED::IS_PED_RELOADING(me) || PED::IS_PED_DUCKING(me) ||
        PED::IS_PED_PERFORMING_MELEE_ACTION(me,-1,0) || ui::keyDown(VK_RBUTTON)) {
        if (stepper.posed) { flightpose::carry(0,0,0); flightpose::end(); stepper.posed=false; }
        return;
    }
    const float old=rad(ENTITY::GET_ENTITY_ROTATION(me,2).z);
    const float facing=old+std::remainder(yaw-old,6.2831853f)*(1.f-std::exp(-24.f*dt));
    ENTITY::SET_ENTITY_ROTATION(me,v3(0,0,gameTurn(facing)),2,FALSE);
    // Fast Running changes travel speed, never the choice of walk vs run.
    const float target=sprint ? 1.f : jog ? .78f : 0.f;
    stepper.gait+=(target-stepper.gait)*(1.f-std::exp(-15.f*dt));
    const float run=stepper.gait;
    const float tempo=clampf(std::pow(std::max(.01f,stepper.speed/base),.25f),.68f,1.18f);
    stepper.phase=std::fmod(stepper.phase+dt*6.2831853f*(.96f+.83f*run)*tempo,6.2831853f);
    stepper.blend=std::min(1.f,stepper.blend+dt*6.5f);
    rflight::Body body;
    stridePose(stepper.phase,run,body);
    flightpose::Fit fit;
    if (flightpose::show(me,body,0,0,smooth(stepper.blend),&fit)) {
        stepper.posed=true;
        flightpose::carry(0,0,smooth(stepper.blend)*clampf(-fit.low-stand-fit.hips.z,-.1f,.12f));
    }
}
