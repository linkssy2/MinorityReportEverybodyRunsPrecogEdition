"""Private original trigger/PSR/request/FSM fixture; no generated production edits."""
from pathlib import Path
import hashlib,re,struct,json
from check_initializer_seeds import read,cfg

guards={
0x60060:(0x93,'d8683238f9f7611fb2be978d01312e1b9a0cf63fc655c3e88968266755f8c55e'),
0x60670:(0x16f,'19b5cd4c662660db8ba1fc46db6b18f3ea28866c8bef3b2e519f9d76040991ad'),
0x619d0:(0x60,'9ba045258deeee99608b6d7c165d30721f416e8629016b5fa7cd6dee1983cb8b'),
0x647b0:(0xc5,'f4814deec34318d562e895b7dff37a99d3a69f87cde7a6de073733fefc060601'),
0x64eb0:(0x1f0,'6ad66ae6170b902573b60e0969a0366210353a9dbd3782ad4f3787746d5eed6d'),
0x650a0:(0x2df,'d1579d28ede86c7d5fba351051014a36d279b7834b12b04261052b4d3e2e99e5'),
0x65380:(0x7c,'73b460968b181b9f73ef9cb9a21df2349b0d03003fd03cda1ad6cc728e133a56'),
0x65ff0:(0xc3,'6cbec7ca94531c32f385d45e7446cb61c95f5013da5e3c13b52c7c34f302fa23'),
0x663b0:(0x179,'305a5131996ab68d8848bd136367b91f399c52731d9636003defdc4846688628'),
0x62350:(0x30,'5c318a0b73eb173999d4209c8371f19e0bc963917800617b06ecd8ce957b67e7'),
0x62380:(0x85,'3e67e22053d7829d8ee84451f24fc685c5cda8499eddf58dee8695eb015e06a5'),
0x621e0:(0x13e,'96cf77db27458a45fe6a11a4fbd38de74dca076e8a2c330a5f203468675bf246'),
0x61a30:(0x49,'09982d571df7d548ddb6749d045afc9916e7543b79b5966054e3582e5fb0011f'),
0x62410:(0x52,'18033eadf1c029b48ebc166c11e2039e2160380df8cf61407905ad82f2ca9f65'),
0x61a80:(0xe,'bfbeff456e490be7e463f54c7cf6705dfa44b16447192acd51922ea3258f54b5'),
0x31070:(0x2f,'1d4d953ab5de1675106c0645ceff77c9b0e24fca389edf18bb52b521ac8fc0c7'),
0x35e00:(0x2f,'747e910ef7ba2b7a25280cfeb77eebf7f9bdbe356164097514265989a310d399'),
0x29310:(0x21,'20c788fd0ac93f7dcf6c528ffc686d75c836a3ca25e91c3deda36230faf44fb3'),
}
for address,(length,digest) in guards.items():assert hashlib.sha256(read(address,length)).hexdigest()==digest,hex(address)
assert read(0x647ee,4).hex()=='8b442408'
hook=next(h for h in cfg['hook'] if h['at']==0x647ee)
assert hook['call']=='MinorityRestaurantGateReentry' and 'on_true' not in hook
for address,name,target in [(0x600dc,'MinorityRestaurantGateCompleted',None),(0x623c2,'MinorityRestaurantGateLateEnable',0x623e6),(0x7b9c0,'MinorityRestaurantGateReset',None)]:
 h=next(h for h in cfg['hook']if h['at']==address);assert h['call']==name and h.get('on_true')==target
assert read(0x7b9c0,12).hex()=='81ec98000000535556578be9'
for caller in [0x21ea0,0x7bc99,0x7c0db,0x7c1bf]:
 instruction=read(caller,5);assert instruction[0]==0xe8 and caller+5+struct.unpack('<i',instruction[1:])[0]==0x7b9c0
assert read(0x600dc,5).hex()=='680fff0000' and read(0x623c2,4).hex()=='8b4c240c' and read(0x623e6,5).hex()=='5f32c05ec3'
# Pin runtime graph layout, slot/generation lookup and authored identities.
assert read(0x61a90,7).hex()=='8a411084c0752d'
assert read(0x65291,0x1c).hex()=='568bcbe8e700000084c07464f643384089b3280100000f84bc000000'
assert hashlib.sha256(read(0x2d810,0x35)).hexdigest()=='4737fc3b7c0182eda081bf5038cba833c4a9e26625630f8f5249b3ce26bba97c'
assert read(0x6da33,0x1d).hex()=='8d5424348bc152508d4c2428e88c3fffff8d7b1cb9050000008bf0f3a5'
assert read(0x6da61,9).hex()=='8b4310898538010000'
assert hashlib.sha256(read(0x62a00,0x145)).hexdigest()=='af82f4d75e42d5c8eee06583424767cc87b41e7ae6ac8f8723a22e68a723a576'
entities=json.loads(Path('analysis/l01-mrtl-entities.json').read_text())
data=Path('assets/levels/L01_CS1/L01_A/L01_A.MRT').read_bytes()
graphs={}
for slot in [0,4,5,8,15,16,20,41,42,43,93,94]:
 start=int(entities[slot]['offset'],16);end=int(entities[slot+1]['offset'],16)
 p=data.index(b'PSR_',start,end);size,ne,na=struct.unpack_from('<III',data,p+4)
 assert size==ne*12+na*8
 events=[struct.unpack_from('<III',data,p+16+i*12)for i in range(ne)]
 actions=[struct.unpack_from('<II',data,p+16+ne*12+i*8)for i in range(na)]
 graphs[slot]=(events,actions)
assert graphs[93]==([(0x101,0,2)],[(0xff02,5),(0xff02,4)])
assert graphs[94]==([(0x100,0,2),(0x101,2,2)],[(0xff01,41),(0xff01,42),(0xff02,41),(0xff02,42)])
assert graphs[20]==([(0xff0f,0,3)],[(0xff01,5),(0xff01,4),(0x11,93)])
assert graphs[43]==([(0xff0f,0,3)],[(0xff01,41),(0xff01,42),(0x11,94)])
assert graphs[41]==([(0x300,0,1),(0xff00,1,1),(0xff02,2,1),(0xff03,3,1)],[(0xff01,41),(0xff0d,273),(0xff0d,272),(0x10,94)])
for slot,way,team,order in [(15,13,20,False),(16,14,20,False),(0,10,43,True),(8,9,43,False)]:
 assert graphs[slot]==([(0x200,0,4)],[(0x600,way),(0x302,slot),(0x701,team if order else 17),(0x701,17 if order else team)])
source='\n'.join(p.read_text()for p in Path('generated/game').glob('x86_recomp.*.cpp'))
bodies=[]
for address in [*guards,0x35d60,0x61980]:
 name=f'{address:08X}'
 body=re.search(r'X86_FUNC\(__imp__sub_'+name+r'\) \{.*?\n\}',source,re.S)[0]
 body=body.replace('__imp__sub_','sub_')
 body=re.sub(r'\tX86_SAVE_FLAGS\(\);\n\t[^\n]*Minority\w+\(ctx, base\)[^\n]*\n','',body)
 body=re.sub(r'^\t.*Minority\w+\(ctx, base\).*\n','',body,flags=re.M)
 assert 'Minority' not in body,hex(address)
 if address==0x647b0:
  seam='\t// 000647EE '
  assert body.count(seam)==1
  body=body.replace(seam,'\tif(hooks){X86_SAVE_FLAGS(); MinorityRestaurantGateReentry(ctx,base); cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}\n'+seam)
 if address==0x60060:
  seam='\t// 000600DC ';assert body.count(seam)==1
  body=body.replace(seam,'\tif(hooks){X86_SAVE_FLAGS(); MinorityRestaurantGateCompleted(ctx,base);cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;}\n'+seam)
 if address==0x62380:
  seam='\t// 000623C2 ';assert body.count(seam)==1
  body=body.replace(seam,'\tif(hooks){X86_SAVE_FLAGS(); bool skip=MinorityRestaurantGateLateEnable(ctx,base);cf=ctx.cf;zf=ctx.zf;sf=ctx.sf;of=ctx.of;pf=ctx.pf;if(skip)goto loc_000623E6;}\n'+seam)
 bodies.append(body)
combined='\n'.join(bodies)
dependencies=sorted(set(re.findall(r'\bsub_([0-9A-F]{8})\b',combined)))
decls='\n'.join('X86_FUNC(sub_'+name+');'for name in dependencies)
Path('analysis/progression_gate_native_fixture.inc').write_text('// Private original executable translation.\n'+decls+'\n'+combined)
print('PASS original hallway graph, aggregate occupancy and native door request/completion contracts')
print('Controlled leaves:',' '.join(x for x in dependencies if int(x,16)not in [*guards,0x35d60,0x61980]))
