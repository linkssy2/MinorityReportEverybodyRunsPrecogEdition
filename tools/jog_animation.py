"""Offline, dependency-free directional gait authoring from verified local assets.

Transforms use column vectors internally. Native packed quaternions are wxyz,
and native matrices use row vectors, hence the conjugation at the file boundary.
"""
import math, struct

def add(a,b):return tuple(x+y for x,y in zip(a,b))
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def mul(a,s):return tuple(x*s for x in a)
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def norm(a):return math.sqrt(dot(a,a))
def unit(a):
    n=norm(a);assert n>1e-10
    return mul(a,1/n)
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def conjugate(q):return (q[0],-q[1],-q[2],-q[3])
def qmul(a,b):
    w,x,y,z=a;v,i,j,k=b
    return (w*v-x*i-y*j-z*k,w*i+x*v+y*k-z*j,w*j-x*k+y*v+z*i,w*k+x*j-y*i+z*v)
def rotate(q,v):
    t=mul(cross(q[1:],v),2)
    return add(v,add(mul(t,q[0]),cross(q[1:],t)))
def slerp(a,b,t):
    a=unit(a);b=unit(b);d=dot(a,b)
    if d<0:b=mul(b,-1);d=-d
    if d>.9995:return unit(add(a,mul(sub(b,a),t)))
    angle=math.acos(min(d,1));return mul(add(mul(a,math.sin((1-t)*angle)),mul(b,math.sin(t*angle))),1/math.sin(angle))
def yaw(a):return (math.cos(a/2),0.,math.sin(a/2),0.)
def between(a,b):
    a=unit(a);b=unit(b);d=dot(a,b)
    if d>1-1e-10:return (1.,0.,0.,0.)
    assert d>-1+1e-7 # no antipodal limb directions in the admitted gait
    return unit((1+d,)+cross(a,b))
def matrix_quat(m):
    # Input is the native row matrix transposed to column convention.
    r=[[m[j*4+i] for j in range(3)] for i in range(3)]
    tr=sum(r[i][i] for i in range(3))
    if tr>0:
        s=math.sqrt(tr+1)*2;q=(s/4,(r[2][1]-r[1][2])/s,(r[0][2]-r[2][0])/s,(r[1][0]-r[0][1])/s)
    else:
        i=max(range(3),key=lambda i:r[i][i]);j=(i+1)%3;k=(i+2)%3;s=math.sqrt(1+r[i][i]-r[j][j]-r[k][k])*2
        v=[0.,0.,0.];v[i]=s/4;v[j]=(r[i][j]+r[j][i])/s;v[k]=(r[i][k]+r[k][i])/s
        q=((r[k][j]-r[j][k])/s,)+tuple(v)
    return unit(q)

class Ebf:
    def __init__(self,data):self.data=data;self.at=0;self.nodes=[]
    def take(self,fmt):
        result=struct.unpack_from('<'+fmt,self.data,self.at);self.at+=struct.calcsize('<'+fmt)
        return result[0] if len(result)==1 else result
    def text(self):
        size=self.take('I');assert size<1024
        value=self.data[self.at:self.at+size].rstrip(b'\0').decode();self.at+=size;return value
    def node(self,kind,parent):
        assert kind in (1,8)
        names=[self.text() for _ in range(3)];matrix=self.take('16f');count=self.take('I')
        i=len(self.nodes);self.nodes.append(dict(names=names,matrix=matrix,parent=parent,kind=kind))
        for _ in range(count):self.node(self.take('I'),i)
        tail=[self.text(),self.take('I')]
        if tail[-1]==2:tail.append(self.text())
        tail += [self.text(),self.take('I')]
        tail += [self.take('10f') for _ in range(self.take('I'))]
        self.nodes[i]['tail']=tail
    def parse(self):
        assert self.take('I')==0x454e5459
        self.take('f')
        for _ in range(self.take('I')):self.text();self.node(self.take('I'),-1)
        assert self.at==len(self.data)
        return self.nodes

class Gait:
    arm_parts=('CLAVICLE','UPPERARM','FOREARM','HAND','FINGER0','FINGER01','FINGER1','FINGER11','FINGER2','FINGER21','FINGER3','FINGER31','FINGER4','FINGER41')
    def __init__(self,assets,bones):
        self.assets=assets;self.bones=bones;self.rig=Ebf(assets['hero.ebf']).parse()
        self.index={n['tail'][0]:i for i,n in enumerate(self.rig)}
        self.parents=[n['parent'] for n in self.rig]
        self.rest=[(matrix_quat(n['matrix']),tuple(n['matrix'][12:15])) for n in self.rig]
        self.cache={};self.bone_maps={n:bones(d) for n,d in assets.items() if n.endswith('.anml')}
        self.duration=struct.unpack_from('<f',assets['JB_CALM_RUN.anml'],16)[0]
        self.distance=self.root(1)[2]
        self.means={}
        samples=[self.pose('JB_CALM_RUN',i/80) for i in range(80)]
        for n,k in self.index.items():
            qs=[p[k][0] for p in samples];q=qs[0]
            for _ in range(24):q=unit(tuple(sum(dot(v,q)*v[i] for v in qs) for i in range(4)))
            self.means[n]=q
        self.centers={};self.toes={};self.ground={}
        for side in ('L','R'):
            feet=[];toes=[];ground=[]
            for k in range(120):
                p=k/120;wp=self.world(self.pose('JB_CALM_RUN',p));correction=(0.,0.,self.root(p)[2]-self.distance*p)
                foot=wp[self.index[side+'_FOOT']][1];toe=wp[self.index[side+'_TOE0']][1]
                feet.append(add(foot,correction));toes.append(add(toe,correction));ground.append(min(foot[1],toe[1]))
            self.centers[side]=tuple(sum(v[i] for v in feet)/120 for i in range(3))
            self.toes[side]=tuple(sum(v[i] for v in toes)/120 for i in range(3));self.ground[side]=min(ground)
    @staticmethod
    def u(d,a):return struct.unpack_from('<I',d,a)[0]
    @staticmethod
    def f(d,a):return struct.unpack_from('<f',d,a)[0]
    def channel(self,d,at,constant,quaternion,t):
        width=8 if quaternion else 12
        def value(p):
            if quaternion:return conjugate(unit(struct.unpack_from('<4h',d,p)))
            return struct.unpack_from('<3f',d,p)
        if constant:return value(at)
        count=self.u(d,at);step=width+4;times=[self.f(d,at+8+i*step) for i in range(count)]
        if t<=times[0]:return value(at+12)
        if t>=times[-1]:return value(at+12+(count-1)*step)
        hi=next(i for i,x in enumerate(times) if x>=t);lo=hi-1;r=(t-times[lo])/(times[hi]-times[lo])
        a=value(at+12+lo*step);b=value(at+12+hi*step)
        return slerp(a,b,r) if quaternion else add(a,mul(sub(b,a),r))
    def pose(self,name,phase):
        key=(name,phase)
        if key in self.cache:return list(self.cache[key])
        d=self.assets[name+'.anml'];out=list(self.rest);t=phase*self.f(d,16)
        for n,meta in self.bone_maps[name+'.anml'].items():
            if n not in self.index:continue
            i=self.index[n];track=self.u(d,meta+40)
            if not track:continue
            constant=bool(self.u(d,track+4)&128);p=self.u(d,track+8);q=self.u(d,track+12);rotation,position=out[i]
            if p:position=self.channel(d,p,constant,False,t)
            if q:rotation=self.channel(d,q,constant,True,t)
            out[i]=(rotation,position)
        out[0]=((1.,0.,0.,0.),(0.,0.,0.));self.cache[key]=tuple(out);return out
    def root(self,p):
        d=self.assets['JB_CALM_RUN.anml'];track=self.u(d,self.bone_maps['JB_CALM_RUN.anml']['']+40)
        return self.channel(d,self.u(d,track+8),False,False,p*self.duration)
    def world(self,local):
        out=list(local)
        for i,parent in enumerate(self.parents):
            if parent>=0:
                q,p=out[parent];lq,lp=local[i];out[i]=(qmul(q,lq),add(p,rotate(q,lp)))
        return out
    def derive(self,direction,phase,armed=False):
        source=self.pose('JB_CALM_RUN',phase);sw=self.world(source)
        authored=self.pose('JB_ARMED_QUICK_STRAFE_'+('F_SHOTGUN' if direction=='F' else direction),phase)
        aw=self.world(authored);out=list(authored if armed or direction=='F' else source)
        def arms():
            for side in ('L','R'):
                for part in self.arm_parts:
                    n=side+'_'+part;i=self.index[n];amount=.35 if part in ('UPPERARM','FOREARM') else .6
                    out[i]=(slerp(self.means[n],source[i][0],amount),out[i][1])
        if direction=='F':
            if not armed:arms()
            return out,[]
        angle={'L':-math.pi/2,'R':math.pi/2,'B':0}[direction]
        hip_angle=angle*7/9;upper_angle=0 if armed else angle*2/9;hip_yaw=yaw(hip_angle)
        def progress(v):return (v[0],v[1],-v[2]) if direction=='B' else rotate(yaw(angle),v)
        def anchor(v):return progress(v) if direction=='B' else rotate(hip_yaw,v)
        i=self.index['PELVIS'];q,p=source[i];p=rotate(hip_yaw,p)
        if direction=='B':p=(p[0],p[1]-.03,-p[2])
        out[i]=(qmul(hip_yaw,q),p)
        for j,n in enumerate(('SPINE','SPINE1','SPINE2')):
            i=self.index[n];wp=self.world(out);angle_j=hip_angle+(upper_angle-hip_angle)*(j+1)/3
            q=qmul(conjugate(wp[self.parents[i]][0]),qmul(yaw(angle_j),(aw if armed else sw)[i][0]))
            out[i]=(q,out[i][1])
        if not armed:arms()
        metrics=[];correction=(0.,0.,self.root(phase)[2]-self.distance*phase)
        for side in ('L','R'):
            thigh,calf,foot,toe=[self.index[side+'_'+part] for part in ('THIGH','CALF','FOOT','TOE0')]
            center=self.centers[side];source_toe=add(sw[toe][1],correction);delta=sub(source_toe,self.toes[side]);delta=(delta[0],delta[1],delta[2]*.8)
            target=add(add(anchor(center),rotate(hip_yaw,sub(self.toes[side],center))),progress(delta))
            foot_q=qmul(hip_yaw,sw[foot][0]);target=(target[0],sw[toe][1][1],target[2]);target=sub(target,rotate(foot_q,self.rest[toe][1]))
            delta=sub(add(sw[foot][1],correction),center);delta=(delta[0],delta[1],delta[2]*.8)
            flight=add(anchor(center),progress(delta));flight=(flight[0],sw[foot][1][1],flight[2])
            sole=min(sw[foot][1][1],sw[toe][1][1]);weight=min(1.,max(0.,(self.ground[side]+.15-sole)/.125));weight=weight*weight*(3-2*weight)
            target=add(flight,mul(sub(target,flight),weight))
            if direction=='B':target=add(target,(0.,0.,.12*weight))
            wp=self.world(out);hip=wp[thigh][1];delta=sub(target,hip);distance=norm(delta)
            l1=norm(self.rest[calf][1]);l2=norm(self.rest[foot][1]);assert abs(l1-l2)<distance<l1+l2,(direction,phase,side,distance)
            axis=unit(delta)
            # A mirrored backward foot path must keep the knee anatomically
            # forward. Projecting the donor hip-to-knee vector can cross the
            # new ankle axis and flip the bend plane at mid-stance.
            pole=(0.,0.,1.) if direction=='B' else rotate(hip_yaw,sub(sw[calf][1],sw[thigh][1]))
            pole=sub(pole,mul(axis,dot(pole,axis)))
            assert norm(pole)>(.1 if direction=='B' else 1e-5),(direction,phase,side,norm(pole))
            pole_projection=norm(pole);pole=unit(pole)
            along=(l1*l1-l2*l2+distance*distance)/(2*distance);height=math.sqrt(max(0.,l1*l1-along*along))
            knee=add(hip,add(mul(axis,along),mul(pole,height)))
            tq=qmul(hip_yaw,sw[thigh][0]);cq=qmul(hip_yaw,sw[calf][0])
            tq=qmul(between(rotate(tq,self.rest[calf][1]),sub(knee,hip)),tq)
            cq=qmul(between(rotate(cq,self.rest[foot][1]),sub(target,knee)),cq)
            out[thigh]=(qmul(conjugate(wp[self.parents[thigh]][0]),tq),out[thigh][1])
            out[calf]=(qmul(conjugate(tq),cq),out[calf][1]);out[foot]=(qmul(conjugate(cq),foot_q),out[foot][1])
            actual=self.world(out)[foot][1]
            metrics.append(dict(side=side,reach=distance/(l1+l2),foot_error=norm(sub(actual,target)),pole_projection=pole_projection))
        return out,metrics
