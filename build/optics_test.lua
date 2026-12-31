local events,objects,messages={}, {}, {}
local tick,unload,last,seq=nil,nil,nil,0
local player=string.rep('A',16)
local nVis=0
vise={events={},native={},on_tick=function(f)tick=f end,on_unload=function(f)unload=f end,log=print}
buffer={fromstring=function(x)return x end}
function vise.events.on(s,f) events[s]=f end
function vise.events.emit(s,val)
 assert(s=='hero_models:glow')
 messages[#messages+1]=val
 if val:find("laser") then events["hero_models:state"]("glow on") end
end
function vise.native.call(name,fmt,h,...)
 if name=="PLAYER::PLAYER_PED_ID" then return player end
 if name=="ENTITY::DOES_ENTITY_EXIST" then return h==player or objects[h]~=nil end
 if name=="ENTITY::GET_ENTITY_COORDS" then return 0,0,1 end
 if name=="OBJECT::GET_CLOSEST_OBJECT_OF_TYPE" then local o=last last=nil return o end
 if name=="VISE::_CREATE_OBJECT" then seq=seq+1 last=string.rep(string.char(seq),16) objects[last]={} return 1 end
 if name=="OBJECT::DELETE_OBJECT" then objects[h]=nil end
 if name=="PED::GET_PED_BONE_INDEX" then return 8 end
 if name=="ENTITY::SET_ENTITY_VISIBLE" then objects[h].shown=(...) end
 assert(name~="ENTITY::ATTACH_ENTITY_TO_ENTITY")
 if name=="CLOCK::GET_CLOCK_HOURS" then return 13 end
 if name=="CLOCK::GET_CLOCK_MINUTES" then return 10 end
end
math.atan2=math.atan2 or math.atan
dofile("build/optics64.luau")
local function feed(s,n)
 for i=1,n do events["aegis:optics61"](s) tick(1/60) end
 local seen,hung=0,0
 for k,o in pairs(objects) do if o.shown then seen=seen+1 if o.on then hung=hung+1 end end end
 return seen,hung
end
local lens="10 1 165;12 1 165;"
local a,b=feed(lens,180)
assert(a==0 and b==0 and seq==0)
local s=""
for i=0,9 do s=s..i.." "..(i%2).." 1 1000 500 2000 1050 500 2000 1000 30700 9000;" end
a,b=feed(s..lens,260)
assert(a==20 and b==0)
local r,g=0,0
for _,v in ipairs(messages)do if v:match("laser %d+ 0 0 0")then g=g+1 elseif v:match("laser %d+ 0 1 0")then r=r+1 end end
assert(r>=10 and g>=10)
a,b=feed("11 0 1 0 0 0 80 0 0 0 510 0;"..lens,30)
assert(a==2 and b==0)
tick(.4)
for k,o in pairs(objects) do assert(not o.shown) end
unload()
assert(not next(objects))
print("no wearable light props, 10 simultaneous beams by pair, B, red/green, timeout and cleanup OK")
