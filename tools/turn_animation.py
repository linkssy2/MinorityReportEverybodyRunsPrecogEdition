"""Offline lower-body pivot steps; original upper poses and clocks stay native."""
import math
from jog_animation import add, sub, mul, dot, norm, unit, rotate, yaw, qmul, conjugate, between

class Turn:
    names=[s+'_'+part for s in ('L','R') for part in ('THIGH','CALF','FOOT')]
    def __init__(self,gait): self.gait=gait

    def derive(self,name,phase,direction,cycles):
        g=self.gait;source=g.pose(name,phase);out=list(source);world=g.world(source);metrics=[]
        crouched='CRH' in name or 'CROUCH' in name
        for side in ('L','R'):
            thigh,calf,foot,toe=[g.index[side+'_'+p] for p in ('THIGH','CALF','FOOT','TOE0')]
            # Alternating short pivot steps: recover while lifted, counterturn
            # against the body during stance. This is not forward walking in place.
            p=(phase*cycles+(0 if (side=='L')==(direction<0) else .5))%1
            swing=.32
            if p<swing:
                t=p/swing;s=t*t*(3-2*t);angle=(-1+2*s)*math.radians(11)*direction
                lift=(.055 if crouched else .085)*math.sin(math.pi*t)**2
            else:
                t=(p-swing)/(1-swing);angle=(1-2*t)*math.radians(11)*direction;lift=0
            twist=yaw(angle);target=rotate(twist,world[foot][1]);target=add(target,(0,lift,0))
            foot_q=qmul(twist,world[foot][0]);hip=world[thigh][1];delta=sub(target,hip);distance=norm(delta)
            l1=norm(g.rest[calf][1]);l2=norm(g.rest[foot][1]);limit=l1+l2-.0001
            # Nearly straight authored knees can otherwise exceed their reach
            # during a sideways pivot. Keep the original limb lengths exactly.
            correction=max(0,distance-limit)
            if correction:delta=mul(delta,limit/distance);target=add(hip,delta);distance=limit
            assert abs(l1-l2)+.0001<distance<l1+l2
            axis=unit(delta);pole=sub((0.,0.,1.),mul(axis,axis[2]));assert norm(pole)>.1
            pole=unit(pole);along=(l1*l1-l2*l2+distance*distance)/(2*distance)
            knee=add(hip,add(mul(axis,along),mul(pole,math.sqrt(max(0,l1*l1-along*along)))))
            tq=world[thigh][0];cq=world[calf][0]
            tq=qmul(between(rotate(tq,g.rest[calf][1]),sub(knee,hip)),tq)
            cq=qmul(between(rotate(cq,g.rest[foot][1]),sub(target,knee)),cq)
            out[thigh]=(qmul(conjugate(world[g.parents[thigh]][0]),tq),out[thigh][1])
            out[calf]=(qmul(conjugate(tq),cq),out[calf][1]);out[foot]=(qmul(conjugate(cq),foot_q),out[foot][1])
            actual=g.world(out)
            metrics.append(dict(side=side,lift=lift,reach=distance/(l1+l2),correction=correction,
                error=norm(sub(actual[foot][1],target)),toe_height=actual[toe][1][1]-world[toe][1][1]))
        return out,metrics
