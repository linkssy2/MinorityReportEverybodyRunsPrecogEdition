"""Offline upper-arm reload authoring; no runtime pose solver or ammo changes."""
import math
from jog_animation import add,sub,mul,dot,norm,unit,conjugate,qmul,rotate,slerp,between

def smooth(a,b,t):
    p=min(1.,max(0.,(t-a)/(b-a)))
    return p*p*(3-2*p)

class Reload:
    duration=1.15
    def __init__(self,gait):
        self.gait=gait;self.names=[s+'_'+p for s in ('L','R') for p in gait.arm_parts]
        self.service=gait.pose('JB_armed_reload_shotgun',.5)
        composite=gait.pose('JB_ARMED_IDLE_SHOTGUN',0)
        for name in gait.bone_maps['JB_armed_reload_shotgun.anml']:
            if name in gait.index:composite[gait.index[name]]=self.service[gait.index[name]]
        world=gait.world(composite);spine=world[gait.index['SPINE2']]
        def local(v):return rotate(conjugate(spine[0]),sub(v,spine[1]))
        hand=world[gait.index['R_HAND']][1];grip=world[gait.index['L_HAND']][1]
        self.receiver=local(add(add(hand,mul(sub(grip,hand),.35)),(0.,-.07,0.)))
        self.waist=local(add(world[gait.index['L_UPPERARM']][1],(-.05,-.43,-.05)))
        self.up=rotate(conjugate(spine[0]),(0.,1.,0.))
        self.elbow=local(world[gait.index['L_FOREARM']][1])
    def lower(self,name):
        if 'CRH_STRAFE' in name:return 'JB_ARMED_CRH_CREEP_F_PCRIFLE'
        if 'CRH_' in name:return 'JB_ARMED_CRH_IDLE_PCRIFLE'
        if 'STRAFE' in name:return 'JB_ARMED_QUICK_STRAFE_F_SHOTGUN'
        return 'JB_ARMED_IDLE_SHOTGUN' if 'SHOTGUN' in name.upper() else 'JB_ARMED_IDLE_PCRIFLE'
    def derive(self,name,phase):
        g=self.gait;data=g.assets[name+'.anml'];authored=g.pose(name,min(1.,phase*self.duration/g.f(data,16)))
        out=g.pose(self.lower(name),0)
        for bone in g.bone_maps[name+'.anml']:
            if bone in g.index:out[g.index[bone]]=authored[g.index[bone]]
        weight=smooth(0,.22,phase)*(1-smooth(.80,1,phase))
        pump='SHOTGUN' in name.upper()
        service=g.pose('JB_armed_reload_shotgun',.5+.5*smooth(.70,1.,phase)) if pump else self.service
        for bone in self.names:
            i=g.index[bone];a,p=authored[i];b,_=service[i]
            out[i]=(slerp(a,b,weight),p)
        pose=g.world(out);spine=pose[g.index['SPINE2']]
        target=add(self.waist,mul(sub(self.receiver,self.waist),smooth(.32,.60,phase)))
        target=add(target,mul(self.up,.035*math.sin(math.pi*smooth(.60,.72,phase))))
        target=add(spine[1],rotate(spine[0],target))
        upper,elbow,hand=[g.index['L_'+x] for x in ('UPPERARM','FOREARM','HAND')]
        # Blend the loading reach back into the native pump/grip finish.
        reach_weight=weight*(1-smooth(.70,.86,phase)) if pump else weight
        target=add(pose[hand][1],mul(sub(target,pose[hand][1]),reach_weight))
        shoulder=pose[upper][1];delta=sub(target,shoulder);length=norm(delta)
        l1=norm(g.rest[elbow][1]);l2=norm(g.rest[hand][1]);reach=length/(l1+l2)
        assert abs(l1-l2)<length<l1+l2,(name,phase,reach)
        axis=unit(delta)
        source_axis=unit(sub(pose[hand][1],shoulder))
        pole=sub(pose[elbow][1],shoulder)
        pole=sub(pole,mul(source_axis,dot(pole,source_axis)))
        assert norm(pole)>.005,(name,phase,norm(pole))
        # Transport the authored bend plane with the wrist axis. Projecting the
        # old elbow directly onto a new axis causes rapid twists near parallel.
        pole=rotate(between(source_axis,axis),unit(pole))
        along=(l1*l1-l2*l2+length*length)/(2*length)
        bend=add(shoulder,add(mul(axis,along),mul(pole,math.sqrt(max(0.,l1*l1-along*along)))))
        uq=qmul(between(rotate(pose[upper][0],g.rest[elbow][1]),sub(bend,shoulder)),pose[upper][0])
        eq=qmul(between(rotate(pose[elbow][0],g.rest[hand][1]),sub(target,bend)),pose[elbow][0])
        out[upper]=(qmul(conjugate(pose[g.parents[upper]][0]),uq),out[upper][1])
        out[elbow]=(qmul(conjugate(uq),eq),out[elbow][1])
        out[hand]=(qmul(conjugate(eq),pose[hand][0]),out[hand][1])
        # At endpoints retain the exact authored arm transforms, including its
        # original bend plane, rather than applying an unnecessary IK rewrite.
        if phase in (0.,1.):
            for bone in self.names:out[g.index[bone]]=authored[g.index[bone]]
        actual=g.world(out)[hand][1]
        return out,dict(reach=reach,error=norm(sub(actual,target)),target=target)
