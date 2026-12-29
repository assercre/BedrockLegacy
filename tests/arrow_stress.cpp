// Compile the actual arrow hook against a small engine test double. This
// exercises callback ordering and geometry without loading the game. Native
// targeting, effect damage, and real entity movement require BDS tests.
#include <algorithm>
#include <vector>
#include <cmath>
#include <string>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <cstddef>
#include "../src/Rules.h"
namespace legacy {
struct Vec3 {
 float x=0,y=0,z=0;
 Vec3 operator+(Vec3 p)const{return {x+p.x,y+p.y,z+p.z};}
 Vec3 operator-(Vec3 p)const{return {x-p.x,y-p.y,z-p.z};}
 Vec3 operator*(float a)const{return {x*a,y*a,z*a};}
 bool operator==(const Vec3&) const = default;
};
struct AABB{Vec3 min,max;};
struct BlockPos{
 int x,y,z;
 BlockPos(Vec3 p):x(int(std::floor(p.x))),y(int(std::floor(p.y))),z(int(std::floor(p.z))){}
 BlockPos(int x,int y,int z):x(x),y(y),z(z){}
 bool operator==(const BlockPos&) const=default;
};
struct Block { bool solid; bool _isSolid()const{return solid;} bool isAir()const{return !solid;} };
struct Dimension{
 BlockPos platform{0,0,0};
 bool hasPlatform=false;
 Dimension& getBlockSourceFromMainChunkSource(){return *this;}
 Block getBlock(BlockPos p) {return {hasPlatform && p==platform};}
 int getMinHeight(){return -64;}
};
enum class ActorType{Arrow,Shulker,Other};
enum class ActorCategory{Undead};
struct HashedString{ HashedString(char const*){} };
struct Actor {
 ActorType kind=ActorType::Other;
 bool alive=true,mRemoved=false,client=false,undead=false,undeadFamily=false;
 Vec3 vel,pos;
 AABB box;
 Dimension dim;
 int moves=0,warps=0;
 bool isAlive(){return alive;}
 bool isClientSide(){return client;}
 bool isType(ActorType type){return kind==type;}
 bool hasFamily(HashedString const&){return undeadFamily;}
 bool hasCategory(ActorCategory){return undead;}
 Vec3 getPosDelta(){return vel;}
 Vec3 getPosition(){return pos;}
 void _setPos(Vec3 p){pos=p;warps++;}
 void lerpMotion(Vec3 v){vel=v;moves++;}
 AABB const& getAABB(){return box;}
 Dimension& getDimension(){return dim;}
};
struct Mob:Actor{int armor=0; int getArmorValue(){return armor;}};
struct Effect {unsigned mId=0;};
template<class T> struct Box {T value; T& get(){return value;}};
struct Arrow:Actor { Box<std::vector<Effect>> mMobEffects; Arrow(){kind=ActorType::Arrow;} };
enum class HitResultType{Tile,Entity};
struct HitResult{
 Vec3 mPos,mStartPos,mRayDir;
 HitResultType mType=HitResultType::Entity;
 Actor* entity=nullptr;
 Actor* getEntity()const{return entity;}
};
struct ProjectileComponent;
namespace SharedTypes::v1_26_50{struct ProjectileOnHitSubcomponent{};}
namespace Json{struct Value{};}
struct OnHitSubcomponent{
 virtual void initFromDefinition(SharedTypes::v1_26_50::ProjectileOnHitSubcomponent const&){}
 virtual void writetoJSON(Json::Value&)const{}
 virtual char const* getName()const=0;
 virtual void doOnHitEffect(Actor&,ProjectileComponent&)=0;
};
struct State{bool mDamageOrEffectsApplied=false,mDestroyOnHit=false;};
struct ProjectileComponent{
 enum class ShouldBounce{Yes,No};
 ShouldBounce mShouldBounce=ShouldBounce::Yes;
 State state,*mHitState=&state;
 bool mHitActor=true,mWasOnGround=true;
 int mOnGroundTime=10,mShakeTime=10;
 Box<std::vector<OnHitSubcomponent*>> mOnHitCommands;
 int origins=0;
 void origin(Actor& a,HitResult const& h){
   origins++;
   for(auto cmd:mOnHitCommands.value)if(cmd)cmd->doOnHitEffect(a,*this);
 }
 void onHit(Actor& a,HitResult const& h);
};
struct EffectDouble: OnHitSubcomponent {
 char const* name;
 Actor* target;
 bool kill=false,throwError=false;
 int count=0;
 EffectDouble(char const* n, Actor* t):name(n),target(t){}
 char const* getName()const override{return name;}
 void doOnHitEffect(Actor& a,ProjectileComponent& c)override{
  count++;
  if(kill)target->alive=false;
  c.mHitState->mDamageOrEffectsApplied=c.mHitState->mDestroyOnHit=true;
  a.vel={-5,-5,-5};
  if(throwError)throw 1;
 }
};
void note(std::string const&){}
#define LL_TYPE_INSTANCE_HOOK(NAME,PRIORITY,CLASS,FUNC,RETURN,...) RETURN CLASS::onHit(__VA_ARGS__)
#include "../src/Arrows.h"
#undef LL_TYPE_INSTANCE_HOOK
void toggles(unsigned m){activeFeatures.store((m&1?bit(Feature::A1):0)|(m&2?bit(Feature::A2):0)|(m&4?bit(Feature::F13):0));}
struct Case {
 Arrow arrow; Mob mob; HitResult h; ProjectileComponent c;
 EffectDouble potion{"arrow_effect",&mob},impact{"impact_damage",&mob};
 Case(unsigned fx=6) {
  arrow.vel={0,-.8f,0};
  if(fx!=0)arrow.mMobEffects.get().push_back({fx});
  c.mOnHitCommands.get()={&potion,&impact};
  h.entity=&mob;
 }
 void shell(int x, int y,int z,float top, float low, bool closed=false, bool floor=true){
  mob.kind=ActorType::Shulker;mob.armor=closed?20:0;
  mob.box={{x+.01f,low,z+.01f},{x+.99f,top,z+.99f}};
  mob.dim.platform={x,y,z};mob.dim.hasPlatform=floor;
  h.mStartPos={x+.5f,top+.4f,z+.5f}; h.mPos={x+.5f,top,z+.5f};h.mRayDir=arrow.vel;
 }
 void run(){
  c.onHit(arrow,h);
  assert(c.mOnHitCommands.value[0]==&potion && c.mOnHitCommands.value[1]==&impact);
  assert(c.mShouldBounce==ProjectileComponent::ShouldBounce::Yes);
  assert(potion.count<=1&&impact.count<=1);
 }
 bool lifted(){return arrow.moves && arrow.vel.y>0 && arrow.warps;}
};
void straight(){
 unsigned n=0,passed=0;
 for(unsigned m=0;m<8;m++){
  toggles(m);
  for(unsigned effect=0;effect<64;effect++)for(unsigned state=0;state<128;state++)for(unsigned speed=0;speed<8;speed++){
    Case t(effect);
    t.mob.undead=state&1;t.mob.undeadFamily=state&2;
    t.potion.kill=state&4;t.impact.kill=state&8;
    if(state&16)t.arrow.mMobEffects.get().push_back({19});
    if(state&32)t.h.mType=HitResultType::Tile;
    t.arrow.client=state&64;
    auto v=t.arrow.vel=Vec3{float(speed)*.2f, (int(speed)-4)*.15f, -.75f};
    bool should=!(state&112) && t.potion.kill && ((effect==6&&(state&3)&&(m&2))||(effect==7&&!(state&3)&&(m&1)));
    t.run();
    assert((t.arrow.moves==1)==should);
    assert(t.potion.count==1 && t.impact.count==!should);
    if(should){assert(t.arrow.vel==v);assert(!t.c.mHitActor);++passed;}
    ++n;
  }
 }
 printf("Straight %u matched, %u kept including RAII callback restoration.\n",n,passed);
 toggles(7);
 Case t(7);t.potion.throwError=true;
 try{t.run();assert(false);}catch(int){assert(t.c.mOnHitCommands.value[0]==&t.potion && t.c.mOnHitCommands.value[1]==&t.impact && t.c.mShouldBounce==ProjectileComponent::ShouldBounce::Yes);}
}
void grid(){
 toggles(7);
 const int xyz[]={-16385,-4097,-257,-32,-17,-16,-15,-1,0,1,15,16,17,31,32,255,256,4095,16383};
 int count=0,correct=0,miss[5]={};
 for(int x:xyz)for(int z:xyz)for(int y=-60;y<=313;y++)for(int n=0;n<5;n++){
   float top=y+1.f+(n==1?.98f:n==2?1.f:.1f);
   float low=(n==0||n==3||n==4)?y-1.99f:(n==1?y+.25f:y-.05f);
   Case t;t.shell(x,y,z,top,low,n==4,n!=3);
   t.run();
   bool want=n!=3;
   count++; if(t.lifted()==want)correct++;else miss[n]++;
 }
 printf("Height grid %d cases, %d expected; mismatches typical=%d bottomInside=%d integerTop=%d air=%d closed=%d\n",count,correct,miss[0],miss[1],miss[2],miss[3],miss[4]);
 assert(correct==count);
}
void diagonal(){
 toggles(7);
 int n=0,miss=0,falsePos=0,wrongPos=0;
 for(int i=0;i<=200;i++)for(int j=-40;j<=40;j++)for(int dy=1;dy<=20;dy++){
  Case t;t.shell(15,242,-16,243.1f,240.f,true);
  float h=dy*.01f;
  Vec3 start={15.f+i*.005f,243.1f+h,-15.5f};
  Vec3 vel={j*.015f,-.25f,0.f};
  t.h.mStartPos=t.h.mPos=start;t.arrow.vel=t.h.mRayDir=vel;
  float ix=start.x+vel.x*(start.y-t.mob.box.max.y)/(-vel.y);
  bool inside=ix>=t.mob.box.min.x && ix<=t.mob.box.max.x;
  t.run();n++;
  if(!inside&&t.lifted())falsePos++;
  if(inside&&!t.lifted())miss++;
  if(inside&&t.lifted()&&std::abs(t.arrow.pos.x-ix)>.001f)wrongPos++;
 }
 printf("Expanded-margin diagonal contacts %d outside-plane lifts=%d missed=%d wrongXZ=%d\n",n,falsePos,miss,wrongPos);
 assert(!falsePos && !miss && !wrongPos);
}
void arcs(){
 toggles(7);
 int64_t cycles=0,drifts=0;
 int maxPeriod=0,minPeriod=99;
 for(int i=0;i<512;i++){
  Case t(6);
  const int x=(i%17-8)*16-1,z=(i%13-6)*16;
  int y=-62+i%375;
  float high=y+1.f+(i%7)*.125f+.07f;
  t.shell(x,y,z,high,high-1.95f,false);
  t.run();assert(t.lifted());
  int period=0;
  auto launch=t.arrow.pos;
  for(int f=1;f<=8192;f++){
   t.potion.count=t.impact.count=0;
   t.arrow.vel.y=t.arrow.vel.y*.99f-.05f;
   t.h.mStartPos=t.h.mPos=t.arrow.pos;
   t.h.mRayDir=t.arrow.vel;
   t.arrow.moves=t.arrow.warps=0;
   bool expectedLift=(t.h.mPos.y+t.arrow.vel.y<=high);
   t.run();period++;
   if(expectedLift){
    assert(t.lifted()&&t.potion.count==1&&t.impact.count==0);
    if(!(t.arrow.pos==launch))drifts++;
    maxPeriod=std::max(period,maxPeriod);
    minPeriod=std::min(period,minPeriod);
    cycles++;period=0;
   } else assert(!t.lifted() && t.potion.count==0 && t.impact.count==0);
  }
 }
 assert(!drifts && minPeriod==8 && maxPeriod==8);
 printf("Synthetic 512x8192 ticks, lifts=%lld period=[%d,%d] drifts=%lld\n",(long long)cycles,minPeriod,maxPeriod,(long long)drifts);
}
void adjacent(){
 toggles(7);
 int64_t transitions=0;
 for(int i=0;i<16384;i++){
  unsigned fx=6+(i&1);
  bool undead=fx==6;
  Case t(fx);Mob target;target.undead=undead;
  t.shell(-16,242,16,243.1f,241.4f,false);
  auto assertKill=[&](){
   auto before=t.arrow.vel;
   t.h.entity=t.potion.target=t.impact.target=&target;
   t.potion.kill=true;t.potion.count=t.impact.count=0;
   t.arrow.moves=t.arrow.warps=0;target.alive=true;
   t.run();
   assert(!target.alive && t.arrow.vel==before && !t.lifted() && t.potion.count==1&&t.impact.count==0);
   transitions++;
  };
  auto assertLift=[&](){
   t.h.entity=t.potion.target=t.impact.target=&t.mob;
   t.arrow.vel={0,-.8f,0};
   t.potion.kill=false;t.potion.count=t.impact.count=0;
   t.arrow.moves=t.arrow.warps=0;
   t.run();
   assert(t.mob.alive && t.lifted() && t.potion.count==1 && t.impact.count==0);
   transitions++;
  };
  for(int j=0;j<12;j++){
   if((i>>j)&1){assertLift();assertKill();}
   else {assertKill();assertLift();}
  }
 }
 printf("Mixed shell and lethal callback order %lld dispatches, zero state leaks.\n",(long long)transitions);
}
}
int main(){
    legacy::straight();
    legacy::grid();
    legacy::diagonal();
    legacy::adjacent();
    legacy::arcs();
}
