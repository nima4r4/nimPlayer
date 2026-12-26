/* The opening of the website: rays break out of a white triangle, it bursts in one white flash,
   you fly through a tunnel of play signs and a gate, and the neon sign lights up.
   Any click, key or scroll ends it. A click on the sign plays it again. Without WebGL 2, or with reduced motion, the page simply appears. */
{
const root=document.documentElement,$=s=>document.querySelector(s),sign=$('#sign'),line=$('#line'),page=$('#page'),NS='http://www.w3.org/2000/svg';
const SHADER=`#version 300 es
precision highp float;
/* The play tunnel. Everything is calculated per pixel, with real motion blur, so nothing flickers or stutters at high speed. */
out vec4 frag;
uniform vec2 org,vp;
uniform float unit,z,blur,sp,warm,light,roll,gate,bg,fade,hit,time,white,whiteO,ray,rayI,seed,seedI,front,heat,wave[3],waveI[3];
const vec2 C=vec2(640.,330.);
float h11(float n){return fract(sin(n*127.1+3.7)*43758.5453);}
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
vec3 tube(float id){int m=int(mod(id,3.)),n=int(mod(id,6.));
 vec3 a=m==0?vec3(.48,.36,1.):m==1?vec3(.22,.66,1.):vec3(1.,.24,.545);
 vec3 b=n==0?vec3(1.,.616,.235):n==1?vec3(.24,.94,.66):n==2?vec3(.21,.816,.9):n==3?vec3(.416,.608,1.):n==4?vec3(.655,.545,1.):vec3(1.,.498,.69);
 return mix(a,b,warm);}
float tri(vec2 p){return max(-p.x/.789,p.x+1.789*abs(p.y));}
void main(){
 /* org: the dot of the i in the sign, in pixels; unit: pixels per unit of the drawing */
 vec2 p=vec2(gl_FragCoord.x-org.x,org.y-gl_FragCoord.y)/unit+vec2(608.,245.);
 vec3 col=vec3(0.);
 vec2 v=p-vp;float rg=tri(v)*.76,shade=1.;
 /* light is bent around the gate */
 if(gate>0.)v*=1.-gate*gate/(rg*rg*.64+gate*gate*.06)*smoothstep(88.,224.,gate);
 float ht=tri(v),mask=1.-smoothstep(front*.72,front,ht);
 vec2 q=vp+v;float h=1.,far=0.;vec2 w=q-C;
 for(int i=0;i<9;i++){vec2 c=mix(C,vp,far);w=rot(-roll*(1.-far*.6))*(q-c);h=max(tri(w),.5);far=mix(far,1./(1.+pow(h/230.,1.3)),.6);}
 float u=log(h/94.)/.35066,n=floor(u-z+.5);
 float slope=h*.35066/((-w.x/.789>w.x+1.789*abs(w.y))?1.267:2.05);
 float width=1.1+h/420.;
 for(int j=-2;j<=2;j++){float id=n+float(j),i=id+z;
  float d=max(0.,abs(u-i)-blur*.5)*slope;
  float o=clamp(.92-.06*max(i,0.),0.,1.)*clamp((i+13.)/3.,0.,1.)*(1.-.55*light);
  float x=abs(u-i)*slope,sig=width+blur*slope*.42,core=exp(-x*x/(sig*sig)),glow=exp(-d/(5.5+h/90.))*.42+exp(-d/26.)*.12*(1.+heat);
  float thin=1./(1.+blur*slope/(width*5.));
  vec3 c=mix(tube(id),vec3(1.),heat*.85);
  o*=mask;col+=o*thin*(c*glow*(1.2+heat)+mix(c,vec3(1.),.45)*core*1.15);}
 /* streaks of light: points at low speed, lines across the whole picture at the speed of light */
 if(sp>.01){float a=atan(v.y,v.x),r=length(v)+.001,th3=tri(v),rho=log(max(th3,.5)/14.);
  for(int L=0;L<3;L++){float cells=46.+float(L)*31.,x=(a/6.28318+.5)*cells,cell=floor(x),s=h11(cell+float(L)*311.);
   float da=(fract(x)-.5-(s-.5)*.5)/cells*6.28318*r;
   float ph=fract(rho*.42*(.7+.6*h11(cell*3.1+float(L)))-z*(.055+.05*s)+s*7.);
   float len=mix(.03+.22*sp,1.15,light);
   float line=smoothstep(0.,.04+len*.25,ph)*(1.-smoothstep(len*.8,len,ph));
   line=mix(line,.35+.65*line,light);float fr=front*(.8+2.6*h11(cell*5.3+float(L)));line*=1.-smoothstep(fr*.6,fr,th3);
   float th=.55+r/520.*(.8+s);
   float e=exp(-da*da/(th*th))+.16*exp(-abs(da)/(th*4.));
   vec3 c=s<.4?vec3(1.):mix(vec3(.55,.8,1.),tube(cell),.35+.4*warm);
   col+=c*e*line*smoothstep(12.,80.,th3)*sp*(s>.5?1.05:.28);}
  /* the light ahead turns blue and white */
  col+=light*(vec3(.55,.78,1.)*exp(-th3/62.)*1.2+vec3(.22,.36,1.)*exp(-th3/260.)*.4);
 }
 /* the white triangle at the beginning, and the fronts of the explosion */
 {vec2 b=p-C;float hb=tri(b);if(seedI>0.){float e=(hb-seed)*.62;float fl=exp(-max(e,0.)/3.),ed=exp(-abs(e)/6.);col+=seedI*(vec3(1.)*fl*2.2+vec3(1.)*ed*1.2+vec3(.8,.88,1.)*exp(-max(e,0.)/(16.+seed*.35))*.55+vec3(.5,.62,1.)*exp(-max(e,0.)/(60.+seed))*.22);
  }
  if(rayI>0.){float an=atan(b.y,b.x)/6.28318+.5,e=max(0.,(hb-seed)*.62),rr=length(b);
   for(int L=0;L<3;L++){float n=L==0?3.:L==1?23.:37.,x=an*n,cell=mod(floor(x),n),s=h11(cell*3.7+float(L)*51.),s2=h11(cell*9.1+float(L)*23.);
    float go=ray-(L==0?.05*mod(cell+2.,3.):.1+.72*pow(s,.8));if(go<=0.)continue;
    float da=(fract(x)-.5-(L==0?0.:(s2-.5)*.6))/n*6.28318*rr;
    if(L==0){float t0=cell==1.?0.:cell==0.?-2.239:2.239,dd=an*6.28318-3.14159-t0;da=dd*rr;}
    float edge=L==0?1.:1.-smoothstep(.3,.5,abs(fract(x)-.5));
    float reach=go*(900.+5200.*go),head=1.-smoothstep(reach*.55,reach,e);
    float th=(L==0?2.6:1.+1.6*s2)*(1.+min(go,1.)*1.4)+e*(L==0?.006:.012);
    float flick=.8+.2*sin(time*(31.+17.*s)+s2*40.);
    float beam=exp(-da*da/(th*th))*1.3+exp(-abs(da)/(th*4.5))*.32;
    float tip=exp(-pow((e-reach*.8)/(8.+reach*.12),2.))*.9;
    col+=rayI*vec3(1.,.98,.95)*beam*head*(exp(-e/(170.+900.*go))+tip)*flick*(L==0?1.1:.45+.6*s2)*edge*smoothstep(0.,2.,hb-seed);}}
  for(int i=0;i<3;i++)if(waveI[i]>0.){float x=(hb-wave[i])/(wave[i]*.045+3.),behind=exp(-max(wave[i]-hb,0.)/(wave[i]*.22+6.))*step(hb,wave[i]);vec3 c=mix(tube(float(i)*2.),vec3(1.),.35+.65*heat);col+=waveI[i]*(c*exp(-x*x)*1.8+vec3(1.)*exp(-x*x*9.)+c*behind*.4);}}
 /* the gate: a dark opening with a glowing edge, in the shape of the play sign */
 if(gate>0.){float R=gate,on=smoothstep(5.,24.,R);shade=mix(1.,smoothstep(R*.9,R*1.03,rg),on);col*=shade;
  float e=abs(rg-R*1.05)*.8/(.22+.78*min(R/170.,1.)+R/420.),an=atan(p.y-vp.y,p.x-vp.x),run=.8+.2*sin(an*3.-time*11.);
  float line=(rg-R*1.2)/(R*.05+3.);
  col+=on*(vec3(1.)*exp(-e*e/30.)*1.8+vec3(.62,.82,1.)*exp(-e/12.)*.9+vec3(.3,.5,1.)*exp(-e/52.)*.5+vec3(.7,.85,1.)*exp(-line*line)*.28)*run;}
 col+=vec3(.8,.9,1.)*hit*exp(-tri(p-vp)/250.)*1.25;
 {float l=dot(col,vec3(.35,.45,.2));col=mix(col,l*mix(vec3(1.5,.72,.36),vec3(1.12,1.08,1.),smoothstep(.35,.9,heat))*1.25,min(1.,heat*1.5));}
 col=1.-exp(-col*1.25);
 vec3 back=mix(vec3(.0196,.0275,.043),mix(vec3(.027,.039,.094),vec3(.078,.102,.227),clamp(p.y/1060.,0.,1.)),bg*shade);
 vec3 o=back+col*(1.-back);
 /* the flash */
 if(white>0.){float hb=tri(p-C),w=white*(1.-smoothstep(whiteO*.72,whiteO,hb));
  float edge=white*exp(-max(hb-whiteO*.8,0.)/(60.+whiteO*.25))*.8;o=1.-pow(1.-min(o,1.),vec3(1.+5.*w));w=pow(w,1.8);o=1.-(1.-o)*(1.-w)*(1.-edge);}
 frag=vec4(mix(vec3(.0196,.0275,.043),o,fade),1.);
}`;
const COLORS=['#ff9d3c','#3df0a8','#35d0e6','#6a9bff','#a78bff','#ff7fb0'];
const cl=x=>x<0?0:x>1?1:x,P=(t,a,b)=>cl((t-a)/(b-a)),io=x=>x<.5?4*x*x*x:1-(2-2*x)**3/2,out=x=>1-(1-x)**3,inn=x=>x*x*x,ss=x=>x*x*(3-2*x),mix=(a,b,x)=>a+(b-a)*x,back=x=>1+2.9*(x-1)**3+1.9*(x-1)**2;
const rnd=(a,b)=>{const x=Math.sin(a*127.1+b*311.7)*43758.5453;return x-Math.floor(x)};
const light=(c,w)=>'#'+[1,3,5].map(k=>Math.round(mix(parseInt(c.slice(k,k+2),16),255,w)).toString(16).padStart(2,'0')).join('');

/* ---- times in seconds: first ray, burst, full speed, landing. While everything is white the flight waits for HOLD seconds ---- */
const T0=.35,TB=.68,TJ=1.88,TD=2.94,END=TD+2.4,HOLD=.4,WHITE=TB+.12,C0={x:640,y:330},DOT={x:608,y:245};
const speed=t=>t<TB?.4:6.5+32*Math.exp(-(t-TB)*3.4)+24*ss(P(t,TJ-.2,TJ+.5));
const Z=[0];for(let k=1;k<=(TD+.4)*240;k++)Z.push(Z[k-1]+speed(k/240)/240);
const zAt=t=>{const x=Math.min(Z.length-1.001,Math.max(0,t*240)),k=Math.floor(x);return mix(Z[k],Z[k+1],x-k)};
const viewAt=t=>{const u=P(t,TB,TJ+.24),env=Math.sin(Math.min(1,u*1.08)*Math.PI)**.8,e=ss(P(t,TJ-.75,TJ+.4));return{u,x:mix(C0.x+Math.sin(u*Math.PI*2)*240*env,DOT.x,e),y:mix(C0.y+Math.sin(u*Math.PI*3)*110*env,DOT.y,e)}};
/* the gate is seen far ahead in the tunnel and comes closer all the time */
const gateAt=t=>t<=TB+.6?0:5*Math.exp(3.72*(1-(1-P(t,TB+.6,TB+1.8))**1.9))*(1+.3*ss(P(t,TB+1.5,TD)))*(1+6.5*inn(P(t,TD-.3,TD+.14)));
const tiny=x=>x<.004?0:x;
function tunnel(t){
  const x=t-TB,sp=speed(Math.min(t,TD)),v=viewAt(t),fast=ss(P(t,TJ-.2,TJ+.5)),burst=x<0?0:Math.exp(-x*2.8),gone=P(t,TD+.08,TD+.2),grow=P(t,T0,TB);
  const q=[0,1,2].map(k=>P(x,k*.05,.34+k*.09)),wave=q.map(q=>90+2600*(1-(1-q)**1.5)),shake=x>0&&x<.5?(1-x/.5)**2*16:0;
  return{vp:[v.x,v.y],z:zAt(t),blur:sp/50,sp:x<0?0:Math.min(1,Math.max((sp-1)/12+burst*.6,.72))*(1-gone),warm:ss(P(t,TB+.35,TJ)),light:x<0?0:Math.max(burst*.95,fast)*(1-gone),
    roll:.55*Math.sin(v.u*Math.PI*2)*(1-ss(P(t,TB+.45,TJ))),gate:gateAt(t),bg:x<0?0:P(x,0,.3)*(1-.75*fast),fade:1-gone,hit:x<0?0:Math.exp(-x*6)*1.1,time:t,
    ray:x<0?grow:1+x*3,rayI:x<0?1:tiny(Math.exp(-x*7)),white:x<0?0:x<.14?1:(1-P(x,.14,.55))**1.8,whiteO:90+7000*P(x,0,.1)**1.8,
    seed:x<0?74*(1+.1*Math.sin(t*9)*(1-P(t,TB-.35,TB-.1)))*(1+.35*inn(grow))*(1+.05*grow*Math.sin(t*83)):100*(1+x*9),seedI:x<0?io(P(t,.05,.45))*(.75+1.2*inn(grow)):tiny(Math.exp(-x*15)*1.6),
    front:x<0?.01:x>.34?99999:wave[0],heat:x<0?1:Math.max(0,1-x/.5),wave,waveI:q.map((q,k)=>q<=0||q>=1?0:(1-q)**.8*(1.15-k*.2)),shake:[Math.sin(t*95)*shake,Math.cos(t*117)*shake*.8]};
}

/* ---- the graphics card: compiled in the background, so that the page never freezes ---- */
let cv=null,G=null,prog=null,par=null,loc={},quality=1;
function start(){
  cv=document.createElement('canvas');cv.id='intro';cv.setAttribute('aria-hidden','true');
  G=cv.getContext('webgl2',{antialias:false,powerPreference:'high-performance'});if(!G)return false;
  par=G.getExtension('KHR_parallel_shader_compile');prog=G.createProgram();
  for(const[type,src]of[[G.VERTEX_SHADER,'#version 300 es\nin vec2 a;void main(){gl_Position=vec4(a,0,1);}'],[G.FRAGMENT_SHADER,SHADER]]){const s=G.createShader(type);G.shaderSource(s,src);G.compileShader(s);G.attachShader(prog,s)}
  G.bindAttribLocation(prog,0,'a');G.linkProgram(prog);document.body.append(cv);return true;
}
function use(){
  if(!G.getProgramParameter(prog,G.LINK_STATUS))return false;
  G.useProgram(prog);G.bindBuffer(G.ARRAY_BUFFER,G.createBuffer());G.bufferData(G.ARRAY_BUFFER,new Float32Array([-1,-1,3,-1,-1,3]),G.STATIC_DRAW);G.enableVertexAttribArray(0);G.vertexAttribPointer(0,2,G.FLOAT,false,0,0);return true;
}
function paint(g){
  const ratio=Math.min(devicePixelRatio||1,1.5,1920/innerWidth)*quality,w=Math.round(innerWidth*ratio),h=Math.round(innerHeight*ratio);
  if(cv.width!=w||cv.height!=h){cv.width=w;cv.height=h}
  g.unit=stage.unit*ratio;g.org=[(stage.x+g.shake[0]*stage.unit)*ratio,h-(stage.y+g.shake[1]*stage.unit)*ratio];
  G.viewport(0,0,w,h);
  for(const n in g){const l=loc[n]??=G.getUniformLocation(prog,n),x=g[n];if(l)x.length==2?G.uniform2f(l,x[0],x[1]):x.length?G.uniform1fv(l,x):G.uniform1f(l,x)}
  G.drawArrays(G.TRIANGLES,0,3);
}

/* ---- the sign itself ---- */
const [letters,dot,beat]=[...sign.children].filter(e=>e.tagName=='g'),word=sign.querySelector('text'),HB='24 213.5 168 213.5 176 208.5 184 213.5 192 213.5 201 198 210.5 226.5 217 213.5 227 213.5 234 209 241 213.5 396 213.5'.split(' ').map(Number);
const make=(name,html,attrs={},parent=sign)=>{const e=document.createElementNS(NS,name);e.innerHTML=html;for(const k in attrs)e.setAttribute(k,attrs[k]);parent.append(e);return e};
const show=(e,o)=>{e.style.opacity=o;e.style.visibility=o>.004?'':'hidden'};
let extra=[],stage=null;
function build(){
  const o=page.getBoundingClientRect(),s=sign.getBoundingClientRect(),k=s.width/420;
  stage={x:s.left+194.5*k,y:s.top+98.2*k,k,unit:Math.max(s.width/860,Math.hypot(innerWidth,innerHeight)/1662)};stage.ratio=stage.unit*860/s.width;
  const defs=make('defs',[[0,171],[171,42],[213,207]].map(([x,w],i)=>`<clipPath id="ci${i}"><path d="M${x} 0h${w}V280H${x}Z"/></clipPath>`).join('')+'<radialGradient id="glow"><stop stop-color="#fff"/><stop offset=".16" stop-color="#fff" stop-opacity=".85"/><stop offset=".45" stop-color="#d9ecff" stop-opacity=".25"/><stop offset="1" stop-color="#d9ecff" stop-opacity="0"/></radialGradient>');
  const fly=[0,1,2].map(i=>make('g',`<g clip-path="url(#ci${i})">${letters.outerHTML}</g>`));
  /* triangles and sparks when the play sign lands */
  const fx=make('g','',{fill:'none','stroke-linejoin':'round','stroke-linecap':'round'});sign.prepend(fx);
  const tris=[0,1,2,3].map(()=>make('g','<path/>'.repeat(5),{},fx));
  const rays=[0,1,2,3,4,5].map(()=>make('path','',{},fx)),flash=make('circle','',{fill:'url(#glow)',cx:193,cy:98.2,r:1},fx);
  /* the line on the page, together with the heartbeat, as one path in page pixels */
  const px=[s.left-o.left,s.top-o.top],d='M'+HB.map((v,i)=>(v*k+px[i%2]).toFixed(1)).join(' ')+line.querySelector('path').getAttribute('d').replace(/^M[^H]+/,'');
  const flow=make('svg','',{id:'flow','aria-hidden':'true',width:o.width,height:innerHeight-o.top},page),full=make('path','',{d,fill:'none'},flow);
  const total=full.getTotalLength(),heart=[...HB].reduce((a,v,i)=>i>1&&i%2==0?a+Math.hypot(v-HB[i-2],HB[i+1]-HB[i-1]):a,0)*k;
  let stop=heart;while(stop<total&&full.getPointAtLength(stop).y<innerHeight-o.top+20)stop+=20;
  const runs=COLORS.map(c=>make('g',[[26,.14],[14,.35],[6,1]].map(([w,a])=>`<path d="${d}" stroke-width="${w*Math.max(.5,k/2.05)}" opacity="${a}"/>`).join(''),{fill:'none',stroke:c,'stroke-linecap':'round','stroke-linejoin':'round'},flow));
  const head=make('circle','',{r:46*Math.max(.5,k/2.05),fill:'url(#glow)'},flow);full.style.visibility='hidden';
  const heartPaths=[...beat.children];heartPaths.forEach(p=>p.setAttribute('pathLength',1));
  stage={...stage,fly,fx,tris,rays,flash,full,runs,head,heart,stop,heartPaths};extra=[defs,...fly,fx,flow];
}
function pose(t){
  const{fly,tris,rays,flash,full,runs,head,heart,stop,heartPaths}=stage,dn=t<TD?0:Math.exp(-(t-TD)*4),up=P(t,TD-.18,TD),all=t>TD+.8;
  /* the play sign grows with the gate, leaps at you and lands as the dot of the i */
  const v=viewAt(t),move=stage.unit/stage.k,size=t<TD?1.75*Math.min(gateAt(t)/235,1.12)*(1-.18*Math.sin(P(t,TD-.42,TD-.18)*Math.PI))*(1+.95*inn(P(t,TD-.25,TD)))*stage.ratio:mix(3.4*stage.ratio,1,back(P(t,TD,TD+.42)));
  show(dot,ss(P(t,TB+.95,TB+1.4)));dot.setAttribute('transform',`translate(${194.5+(v.x-DOT.x)*move} ${98.2+(v.y-DOT.y)*move}) scale(${size}) translate(-194.5 -98.2)`);
  show(letters,all?1:0);
  fly.forEach((g,k)=>{const p=P(t,TD+.03+k*.11,TD+.36+k*.11),z=.03+.97*back(p);show(g,all||p<=0?0:Math.min(1,p*3));g.setAttribute('transform',`translate(${194.5*(1-z)} ${98.2*(1-z)}) scale(${z}) rotate(${(1-out(p))*(k-1)*25} 194.5 98.2)`)});
  tris.forEach((g,k)=>{const p=P(t,TD+k*.07,TD+.62+k*.07);show(g,p>0&&p<1?(1-p)**1.3:0);if(p<=0||p>=1)return;const h=18.3*48**out(p),w=mix(4.4,1.2,p),d=`M${194.5-.789*h} ${98.2-h}V${98.2+h}L${194.5+h} 98.2Z`;g.setAttribute('stroke',light(COLORS[k*2%6],.5*(1-p)));[[10,.05],[6.6,.08],[3.8,.14],[2.1,.28],[1,1]].forEach(([m,a],j)=>{g.children[j].setAttribute('d',d);g.children[j].setAttribute('stroke-width',w*m);g.children[j].setAttribute('opacity',a)})});
  const r=P(t,TD,TD+.5);rays.forEach((p,j)=>{show(p,r>0&&r<1?1-r:0);if(r<=0||r>=1)return;let d='';for(let k=j;k<72;k+=6){const a=(k+rnd(k,1)*.9)/72*Math.PI*2,s=.5+rnd(k,2),c=Math.cos(a),n=Math.sin(a),q=(16.6+161*out(r)*s)/Math.max(-c,c*.5+Math.abs(n)*.866),l=34*(1-r)*s;d+=`M${194.5+c*q} ${98.2+n*q}l${c*l} ${n*l}`}p.setAttribute('d',d);p.setAttribute('stroke',light(COLORS[j],.35));p.setAttribute('stroke-width',1.4)});
  const f=t<TD?up*up*.7:dn*.85;show(flash,f);flash.setAttribute('r',44+161*f);
  /* the heartbeat draws itself and runs on into the page */
  const g=(1-(1-P(t,TD+.12,TD+1.35))**2.4),at=g*stop,h=cl(at/heart),kick=t>TD+.6?Math.exp(-(t-TD-.6)*5)*.9:0;
  show(beat,h?1:0);heartPaths.forEach(p=>h<1?p.setAttribute('stroke-dasharray',h+' 2'):p.removeAttribute('stroke-dasharray'));
  beat.setAttribute('transform',`translate(0 213.5) scale(1 ${1+kick*1.1}) translate(0 -213.5)`);
  show(line,at>heart?1:0);line.style.strokeDasharray=Math.max(0,at-heart)+' 99999';
  show(head,g>0?1-P(t,TD+1.25,TD+1.55):0);if(g>0){const e=full.getPointAtLength(at);head.setAttribute('cx',e.x);head.setAttribute('cy',e.y)}
  runs.forEach((g,j)=>{const q=P(t,TD+.55+j*.13,TD+1.85+j*.13),a=(q*q*.55+q*.45)*(stop+170);show(g,q>0&&q<1?1:0);for(const p of g.children){p.setAttribute('stroke-dasharray',Math.max(.1,Math.min(a,170))+' 99999');p.setAttribute('stroke-dashoffset',-Math.max(0,a-170))}});
  show(word,P(t,TD+.5,TD+.8));root.style.setProperty('--rest',out(P(t,TD+.7,TD+1.3)));
}

/* ---- play and end ---- */
let raf=0,running=false,guard=0,ended=-1e4;
const EVENTS=['wheel','touchmove','keydown','pointerdown','scroll','resize'];
function finish(){
  if(!running)return;running=false;ended=performance.now();cancelAnimationFrame(raf);clearTimeout(guard);for(const e of EVENTS)removeEventListener(e,finish);
  extra.forEach(e=>e.remove());extra=[];
  for(const e of [letters,dot,beat,word,line]){e.style.opacity=e.style.visibility='';e.removeAttribute('transform')}
  for(const p of beat.children){p.removeAttribute('stroke-dasharray');p.removeAttribute('pathLength')}
  line.style.strokeDasharray='';root.style.removeProperty('--rest');root.classList.remove('intro');
  cv?.remove();G?.getExtension('WEBGL_lose_context')?.loseContext();cv=G=prog=null;loc={};
}
function play(){
  if(running)return;running=true;quality=1;root.classList.add('intro');
  try{
    if(scrollY>4||!start())return finish();
    build();pose(0);for(const e of EVENTS)addEventListener(e,finish,{passive:true});
    let last=0,t=-.15,ready=false,asked=performance.now(),slow=0,frames=0;
    const tick=now=>{
      if(!running)return;
      try{
        if(!ready){
          if(par&&!G.getProgramParameter(prog,par.COMPLETION_STATUS_KHR)){if(performance.now()-asked>4000)return finish();raf=requestAnimationFrame(tick);return}
          if(!use())return finish();ready=true;guard=setTimeout(finish,15000);
        }else if(last){
          const dt=(now-last)/1000;t+=Math.min(.1,dt);
          /* too much work for this computer: fewer pixels first, then straight to the page */
          if(++frames>4&&t<TD){slow=slow*.8+dt*.2;if(slow>.026&&quality>.4){quality*=.75;slow=.016}else if(slow>.09)return finish()}
        }
        last=now;
        const at=t<WHITE?Math.max(0,t):t<WHITE+HOLD?WHITE:t-HOLD;
        if(at<TD+.24)paint(tunnel(at));else if(cv.parentNode)cv.remove();
        pose(at);
        at<END?raf=requestAnimationFrame(tick):finish();
      }catch{finish()}
    };
    raf=requestAnimationFrame(tick);
  }catch{finish()}
}
sign.addEventListener('click',()=>{if(performance.now()-ended>600&&!matchMedia('(prefers-reduced-motion:reduce)').matches){scrollTo({top:0,behavior:'instant'});setTimeout(play,60)}});
if(root.classList.contains('intro')){try{sessionStorage.nimIntro=1}catch{}play()}
}
