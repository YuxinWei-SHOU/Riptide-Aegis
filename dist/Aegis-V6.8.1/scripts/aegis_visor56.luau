-- Aegis 6.4. All glow geometry lives on world objects. No UI, post-process or camera projection.
local models={"0xcc4786706fb76aae","0x84c39d1fd1ad14b9","0x1db51f17073deb43","0x011e06bdc1bc2ec3","0xd174d76f6d51da9e"}
local zero=string.rep(string.char(0),16)
local pool,frame,logged={}, {}, {}
local time,seen,lastPower,nextTry,lastActive=0,-1,-1,0,0
local ready,bad,model,owner,pending=false,false,1,nil,nil
local part,probeAt=0,0
local function log(msg) vise.log("Aegis64: "..msg) end
local function call(n,s,...)
 local ok,x,y,z=pcall(vise.native.call,n,s,...)
 if ok then return x,y,z end
 if not logged[n] then logged[n]=true log(n.." "..tostring(x)) end
 return nil
end
local function exists(h)
 return type(h)=="string" and #h==16 and h~=zero and call("ENTITY::DOES_ENTITY_EXIST","h->b",h)==true
end
local function emit(s) vise.events.emit("hero_models:glow",s) end
local function token(h)
 local r=""
 for _,i in ipairs({8,16}) do for k=i,i-7,-1 do r=r..string.format("%02x",string.byte(h,k)) end end
 return r
end
local function hide(q)
 if q.visible then call("ENTITY::SET_ENTITY_VISIBLE","h,b->",q.h,false) q.visible=false end
end
local function remove(h)
 if not exists(h) then return end
 call("ENTITY::SET_ENTITY_VISIBLE","h,b->",h,false)
 call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY","h,b,b->",h,true,true)
 call("OBJECT::DELETE_OBJECT","buf->",buffer.fromstring(h))
 if exists(h) then call("ENTITY::DELETE_ENTITY","buf->",buffer.fromstring(h)) end
end
local function clear()
 for i,q in ipairs(pool) do
  hide(q)
  emit((i-1).." off")
  remove(q.h)
 end
 if pending then pending.cancel=true end
 pool={} owner=nil ready=false bad=false lastPower=-1
end
vise.events.on("aegis:optics61",function(s)
 if type(s)~="string" or #s>2400 then return end
 local out={}
 for line in string.gmatch(s,"([^;]+);") do
  local a={}
  for x in string.gmatch(line,"%-?%d+") do a[#a+1]=tonumber(x) end
  if #a==12 and ((a[1]>=0 and a[1]<=9) or a[1]==11) and (a[2]==0 or a[2]==1) and a[3]>0 then out[a[1]]=a end
 end
 frame=out seen=time
end)
vise.events.on("hero_models:state",function(s)
 if #pool==0 or type(s)~="string" then return end
 if s=="glow on" then
  if not ready then log("world geometry ready, carrier "..model) end
  ready=true
 elseif string.sub(s,1,11)=="glow failed" then bad=true log(s) end
end)
local function shape(q,name,step,color)
 local v=string.format("%s %d %d %d 0",name,step,part,color)
 if q.shape~=v then
  if q.shape==nil then q.wait=time+.36 end
  q.shape=v
  emit((q.i-1).." "..q.token.." "..v)
 end
end
local function fail()
 clear() model=model+1 nextTry=time+.35
 if model>#models then log("no world glow carrier available. Original lens retained") end
end
local function nearest(p)
 return call("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE","v3,f32,u64,b,b,b->h",p.x,p.y,p.z,.50,p.key,false,false,false)
end
local function spawn()
 local x,y,z=call("ENTITY::GET_ENTITY_COORDS","h,b->v3",owner,true)
 if not z then return end
 local p={x=x+((#pool%5)-2)*2.1,y=y+math.floor(#pool/5)*2.1,z=z+27,key=models[model],t=time}
 if exists(nearest(p)) then nextTry=time+.15 return end
 if call("VISE::_CREATE_OBJECT","u64,v3,b->i32",p.key,p.x,p.y,p.z,false)==1 then pending=p
 elseif #pool==0 then fail() else nextTry=time+.45 end
end
local function collect()
 local p=pending local h=nearest(p)
 if not exists(h) then
  if time-p.t>5 then pending=nil if #pool==0 and not p.cancel then fail() end end
  return
 end
 for _,q in ipairs(pool) do if h==q.h then return end end
 pending=nil
 if p.cancel then remove(h) return end
 call("ENTITY::SET_ENTITY_VISIBLE","h,b->",h,false)
 call("ENTITY::SET_ENTITY_AS_MISSION_ENTITY","h,b,b->",h,true,true)
 call("ENTITY::SET_ENTITY_COLLISION","h,b,b,b->",h,false,false,false)
 call("ENTITY::FREEZE_ENTITY_POSITION","h,b->",h,true)
 call("OBJECT::SET_ENTITY_FLAG_SUPPRESS_SHADOW","h,b->",h,true)
 local q={h=h,i=#pool+1,token=token(h),visible=false}
 pool[q.i]=q
 if q.i==1 then probeAt=time end
 shape(q,"laser",0,1)
 nextTry=time+.028
end
local function show(q)
 q.used=true
 if not q.visible and ready and time>=q.wait then
  call("ENTITY::SET_ENTITY_VISIBLE","h,b->",q.h,true)
  q.visible=true
 end
end
local function scale(q,n)
 if not q.scale or math.abs(q.scale-n)>.003 then
  q.scale=n
  call("OBJECT::_SET_OBJECT_SCALE","h,f32->",q.h,n)
 end
end
local function beam(q,v,k)
 if not q then return end
 local x,y,z=v[k]*.001,v[k+1]*.001,v[k+2]*.001
 local dx,dy,dz=v[10]*.001-x,v[11]*.001-y,v[12]*.001-z
 local d=math.sqrt(dx*dx+dy*dy+dz*dz)
 if d<.08 or d>120 then return end
 local step=math.min(42,math.max(0,math.ceil(math.log(math.max(1,d))/math.log(1.12)-.01)))
 shape(q,"laser",step,v[2]==1 and 0 or 1)
 scale(q,math.min(1,d/1.12^step))
 call("ENTITY::SET_ENTITY_COORDS_NO_OFFSET","h,v3,b,b,b,f32->",q.h,x,y,z,false,false,false,0)
 call("ENTITY::SET_ENTITY_ROTATION","h,v3,i32,b->",q.h,math.asin(math.max(-1,math.min(1,dz/d))),0,math.atan2(-dx,dy),2,true)
 show(q)
end
local lastLux=0
local function update(dt)
 time=time+dt
 if time-seen>.32 then frame={} end
 if pending then collect() end
 if model>#models then return end
 if not next(frame) then
  for _,q in ipairs(pool) do hide(q) end
  if time-lastActive>4 and #pool>0 then clear() end
  return
 end
 lastActive=time
 local ped=call("PLAYER::PLAYER_PED_ID","->h")
 if not exists(ped) or (owner and owner~=ped) then clear() return end
 owner=ped
 if bad or (#pool>0 and not ready and time-probeAt>3.5) then fail() return end
 local want=0
 for _ in pairs(frame) do want=want+2 end
 if (#pool==0 or ready) and #pool<math.min(20,want) and not pending and time>=nextTry then spawn() end
 if not ready then return end
 for _,q in ipairs(pool) do
  if not exists(q.h) then clear() return end
  q.used=false
 end
 if time>=lastLux then
  lastLux=time+.4
  local hour=(call("CLOCK::GET_CLOCK_HOURS","->i32") or 12)+(call("CLOCK::GET_CLOCK_MINUTES","->i32") or 0)/60
  local day=math.max(0,math.min(1,(hour-5.5)/3,(19.5-hour)/4))
  if (call("INTERIOR::GET_INTERIOR_FROM_ENTITY","h->i32",ped) or 0)~=0 then day=0 end
  local intensity=165
  local lux=math.floor(4*50^(math.floor(day*9+.5)/9)*math.max(.25,intensity/130)*10+.5)/10
  if lastPower~=lux then emit(string.format("power %.1f",lux)) lastPower=lux end
 end
 local n=0
 local function pair(v)
  if not v or v[3]<=0 then return end
  beam(pool[n+1],v,4) beam(pool[n+2],v,7) n=n+2
 end
 pair(frame[11])
 for i=0,9 do pair(frame[i]) end
 for _,q in ipairs(pool) do if not q.used then hide(q) end end
end
vise.on_tick(function(dt)
 local ok,reason=pcall(update,dt)
 if not ok then log("disabled "..tostring(reason)) model=#models+1 pcall(clear) end
end)
vise.on_unload(function()
 clear()
 if pending then collect() end
end)
log("optics loaded")
