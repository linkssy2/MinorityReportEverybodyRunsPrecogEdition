"""Check authored reload reach against alternate retail skeletons before enabling them."""
import json
from pathlib import Path
import prepare_reload_pose as source
from jog_animation import Gait, Ebf, matrix_quat, norm, sub, dot
from reload_animation import Reload

report=[]
for rig,hero in enumerate(('nikki','moseley'),1):
    entries=source.source.package((source.root/'assets/hero'/f'{hero}.gz').read_bytes())
    gait=Gait.__new__(Gait)
    gait.assets={**source.assets,**entries}
    gait.rig=Ebf(next(v for k,v in entries.items() if k.endswith('.ebf'))).parse()
    gait.index={n['tail'][0]:i for i,n in enumerate(gait.rig)}
    gait.parents=[n['parent'] for n in gait.rig]
    gait.rest=[(matrix_quat(n['matrix']),tuple(n['matrix'][12:15])) for n in gait.rig]
    gait.bones=source.bones
    gait.bone_maps={n:source.bones(d) for n,d in gait.assets.items() if n.endswith('.anml')}
    gait.cache={}
    author=Reload(gait)
    for index,name in enumerate(source.names):
        metrics=[];packed_error=0;step=0;previous=None
        variant=source.variants[rig*5+index]
        gait.assets['private.anml']=variant;gait.bone_maps['private.anml']=source.bones(variant)
        gait.cache={}
        for frame in range(241):
            pose,metric=author.derive(name,frame/240)
            metrics.append(metric)
            packed=gait.pose('private',frame/240)
            for bone in gait.bone_maps['private.anml']:
                if bone in gait.index:pose[gait.index[bone]]=packed[gait.index[bone]]
            world=gait.world(pose)
            if frame%5==0:packed_error=max(packed_error,norm(sub(world[gait.index['L_HAND']][1],metric['target'])))
            rotations=[packed[gait.index[b]][0] for b in author.names]
            if previous:
                import math
                step=max(step,max(2*math.acos(min(1,abs(dot(a,b))))*180/math.pi for a,b in zip(previous,rotations)))
            previous=rotations
        row=dict(hero=hero,clip=name,max_reach=max(m['reach'] for m in metrics),
                 max_error=max(m['error'] for m in metrics),packed_hand_error=packed_error,max_step_degrees=step)
        report.append(row)
        print(row)
        assert row['max_reach']<1.001 and row['max_error']<.00001 and packed_error<.003 and step<6
(source.root/'analysis/alternate-reload-pose-check.json').write_text(json.dumps(report,indent=2)+'\n')
