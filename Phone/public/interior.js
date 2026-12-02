import * as T from './three.module.min.js';

const grainCache = new Map();
function surface(kind){
 if(grainCache.has(kind))return grainCache.get(kind);
 const size=256, pixels=new Uint8Array(size*size*4);
 let seed=131;
 for(let y=0;y<size;y++)for(let x=0;x<size;x++){
  seed=(1664525*seed+1013904223)>>>0;
  const noise=(seed/4294967296-.5)*9;
  const wood=Math.sin(x*.17+1.8*Math.sin(y*Math.PI/128)+Math.sin(x*Math.PI/32))+
   .5*Math.sin(x*.49+Math.sin(y*Math.PI/64));
  const weave=(x%4===0?-12:1)+(y%4===0?-9:1);
  const value=Math.min(255,239+noise+(kind==='oak'?wood*7:weave));
  const i=(y*size+x)*4;
  pixels[i]=pixels[i+1]=pixels[i+2]=value;pixels[i+3]=255;
 }
 const map=new T.DataTexture(pixels,size,size);
 map.wrapS=map.wrapT=T.RepeatWrapping;map.magFilter=T.LinearFilter;map.minFilter=T.LinearMipmapLinearFilter;map.generateMipmaps=true;map.colorSpace=T.SRGBColorSpace;map.needsUpdate=true;
 grainCache.set(kind,map);return map;
}
function planarUV(geometry,scale){
 const p=geometry.attributes.position,n=geometry.attributes.normal,uv=new Float32Array(2*p.count);
 for(let i=0;i<p.count;i++){
  const x=Math.abs(n.getX(i)),y=Math.abs(n.getY(i)),z=Math.abs(n.getZ(i));
  uv[2*i]=(x>z&&x>y?p.getZ(i):p.getX(i))*scale;
  uv[2*i+1]=(y>x&&y>z?p.getZ(i):p.getY(i))*scale;
 }
 geometry.setAttribute('uv',new T.BufferAttribute(uv,2));
}
export function finishSurface(mesh,name){
 mesh.castShadow=['Olive','Linen','Brass','Cobalt','Clay','Leaf','LeafLight','Petrol'].includes(name);
 const wood=['Oak','OakShade','Walnut'].includes(name);
 if(wood||['Olive','Rug','Linen'].includes(name)){
  planarUV(mesh.geometry,wood?.92:1.5);
  mesh.material.map=surface(wood?'oak':'linen');
 }
 if(name==='Brass'){mesh.material.metalness=.52;mesh.material.roughness=.43;}
}
function coffeeTable(scene){
 const table=new T.Group();table.position.set(-1.40,0,-.55);scene.add(table);
 const mat=(color,roughness=.76)=>new T.MeshStandardMaterial({color,roughness});
 const oak=mat(0x896044), linen=mat(0xd1bd9f),cover=mat(0x495e53), pages=mat(0xe1d2b7);
 function add(geo,material,x,y,z){const m=new T.Mesh(geo,material);m.position.set(x,y,z);m.castShadow=true;m.receiveShadow=true;table.add(m);return m;}
 const top=add(new T.CylinderGeometry(.40,.39,.038,64),oak,0,.325,0);top.scale.z=.68;
 for(const x of [-.20,.20]){const leg=add(new T.CylinderGeometry(.052,.076,.31,28),oak,x,.155,0);leg.scale.z=1.5;}
 function book(x,y,z,angle,material){
  const g=new T.Group();table.add(g);g.position.set(x,y,z);g.rotation.y=angle;
  for(const [dy,h,m] of [[0,.028,pages],[-.015,.005,material],[.015,.005,material]]){
   const v=new T.Mesh(new T.BoxGeometry(.20,h,.14),m);v.position.y=dy;v.castShadow=true;g.add(v);
  }
 }
 book(-.09,.36,.005,.14,cover);book(-.098,.394,0,-.08,linen);
 const cup=mat(0xd3baa0,.46);
 add(new T.CylinderGeometry(.037,.028,.065,36),cup,.15,.379,-.04);
 add(new T.CylinderGeometry(.032,.032,.001,32),mat(0x36231c),.15,.412,-.04);
 const handle=add(new T.TorusGeometry(.018,.004,8,24),cup,.187,.387,-.04);handle.scale.y=1.15;
}
const palettes={
 day:[0xfff4e5,1.65,0xfff6ec,.96,0xdef0ff,1,1.13],
 gold:[0xffce97,1.57,0xffe3c0,.83,0xd6e3f8,.84,1.09],
 evening:[0xffd2a6,1.02,0xb8c9dc,.58,0x9bb4d4,.69,.97]
};
export function furnish(scene,renderer,key,sky,fill){
 coffeeTable(scene);
 const lamp=new T.PointLight(0xffbb79,0,3,2);lamp.position.set(-.30,1.17,-1.52);scene.add(lamp);
 function apply(name){
  const p=palettes[name]||palettes.day;
  key.color.setHex(p[0]);key.intensity=p[1];sky.color.setHex(p[2]);sky.intensity=p[3];fill.color.setHex(p[4]);fill.intensity=p[5];renderer.toneMappingExposure=p[6];
  key.position.set(name==='gold'?-3.5:-2.8,name==='gold'?2.1:3.3,3.9);lamp.intensity=name==='evening'?1.1:name==='gold'?.34:.08;
 }
 let initial='day';try{initial=localStorage.getItem('danielleLighting')||'day';}catch{}
 apply(initial);window.addEventListener('roomlighting',e=>apply(e.detail));
}
