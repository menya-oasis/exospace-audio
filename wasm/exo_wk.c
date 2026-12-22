/* wasm/exo_wk.c -> index.html の WK_B64
   作り方: clang --target=wasm32 -O2 -msimd128 -mbulk-memory -ffp-contract=off -fno-math-errno -fno-trapping-math -nostdlib
     -Wl,--no-entry -Wl,--export-dynamic -Wl,--import-memory -Wl,--strip-all -Wl,-z,stack-size=16384 -o exo_wk.wasm exo_wk.c
   できた exo_wk.wasm を base64 にして、index.html の WK_B64 と入れ替えます。 */
// ExoSpace Pro 20 / AIR 8: the hot loops (same sums as the JavaScript versions in index.html)
#include <wasm_simd128.h>
typedef double D; typedef v128_t V; typedef int I;
#define X __attribute__((visibility("default")))
#define R restrict
#define N_ 128
#define ld(p) wasm_v128_load(p)
#define st(p,v) wasm_v128_store(p,v)
#define sp wasm_f64x2_splat
#define mk wasm_f64x2_make
#define add wasm_f64x2_add
#define sub wasm_f64x2_sub
#define mul wasm_f64x2_mul
static inline D flo(D x){return __builtin_floor(x);}
static D sq(D x){return __builtin_sqrt(x);}
// y += g * linear interpolation of the ring at pos ..
static void tap(D*R y,const D*R b,I mask,D pos,D g,I n){
  D f=flo(pos);D fr=pos-f;I i0=((I)(long long)f)&mask;D a=g*(1.0-fr),c=g*fr;
  if(i0+n<=mask){const D*R q=b+i0;for(I i=0;i<n;i++)y[i]+=a*q[i]+c*q[i+1];}
  else for(I i=0;i<n;i++)y[i]+=a*b[(i0+i)&mask]+c*b[(i0+i+1)&mask];
}
static void get(D*R y,const D*R b,I mask,I i0,I n){for(I i=0;i<n;i++)y[i]=b[(i0+i)&mask];}
static void ap(D*R buf,I d,I t,D g,D*R x,I n){I q=t%d;for(I i=0;i<n;i++){D wd=buf[q],w=x[i]+g*wd;buf[q]=w;x[i]=-g*w+wd;if(++q==d)q=0;}}
static D sin1(D p){ // sin(2 pi p), 0 <= p < 1
  D s=1.0;if(p>=0.5){p-=0.5;s=-1.0;}if(p>0.25)p=0.5-p;D x=6.283185307179586477*p,z=x*x;
  return s*x*(1.0+z*(-1.0/6+z*(1.0/120+z*(-1.0/5040+z*(1.0/362880+z*(-1.0/39916800+z*(1.0/6227020800.0+z*(-1.0/1307674368000.0+z*(1.0/355687428096000.0)))))))));
}
// 16-point Hadamard over a block, scaled by sc
static void had(D (*W)[N_],I N,D sc){V q=sp(sc);
  for(I j=0;j<16;j+=4)for(I i=0;i<N;i+=2){V a=ld(&W[j][i]),b=ld(&W[j+1][i]),c=ld(&W[j+2][i]),d=ld(&W[j+3][i]),e=add(a,b),f=sub(a,b),h=add(c,d),k=sub(c,d);st(&W[j][i],add(e,h));st(&W[j+1][i],add(f,k));st(&W[j+2][i],sub(e,h));st(&W[j+3][i],sub(f,k));}
  for(I j=0;j<4;j++)for(I i=0;i<N;i+=2){V a=ld(&W[j][i]),b=ld(&W[j+4][i]),c=ld(&W[j+8][i]),d=ld(&W[j+12][i]),e=add(a,b),f=sub(a,b),h=add(c,d),k=sub(c,d);st(&W[j][i],mul(add(e,h),q));st(&W[j+4][i],mul(add(f,k),q));st(&W[j+8][i],mul(sub(e,h),q));st(&W[j+12][i],mul(sub(f,k),q));}
}
static void put(D*R b,I mask,I i0,const D*R y,I n){for(I i=0;i<n;i++)b[(i0+i)&mask]=y[i];}
static D Z[16][N_];
static D M[N_],SM[N_],SS[N_],OL[N_],OR[N_],FM[N_],FS[N_],WL[N_],WR[N_],XN[N_],XF[N_],eG[N_],lG[N_],aG[N_],lS[N_],xG[N_],XS[N_];
static D Y[16][N_],W[16][N_],LM[5][N_],LL[5][N_],LR[5][N_],T2[6][N_],UG[6][N_];
enum{IN_L,IN_R,OUT_L,OUT_R,WET_L,WET_R,SMB,SSB,SMMASK,HLB,HRB,HFMASK,LPST,ENVST,ERST,ERSS,APB,APLEN,APSTR,SPB,SPLEN,SPSTR,FDNB,FDNLEN,FDNDLY,FDNLP,LFOPH,LFOOFF,LFOD,UMLP,UMENV,UMG,DIRL,DIRR,DIRMASK,EXTST,GAIN,PRM,ERTAB,FDNGB,FDNA,LFOINC,AIRL,AIRR,UMALPHA,UMAF,UMAS,UMREL,PLUS,EIX,PIX,VON,V1,V2,VD1,VD2,VL,VS};
#define DP(k) ((D*)p[k])
#define IP(k) ((I*)p[k])
static int par(int a){return __builtin_popcount(a)&1;}
// Y -> outputs WL / WR, the lines' next inputs into fb (q: the VFM's table, von - 1 its clock)
static void mix16(I n,I N,D*fb,I L,I von,const I*q){I fm=L-1;
  // 16-point Hadamard over the block (two samples at a time), outputs = rows 5 / 6, send = rows 3 / 10
  for(I i=0;i<N;i++){WL[i]=WR[i]=0;}
  for(I j=0;j<16;j++){D a=par(5&j)?-.25:.25,b=par(6&j)?-.25:.25;const D*R y=Y[j];for(I i=0;i<N;i++){WL[i]+=a*y[i];WR[i]+=b*y[i];}}
  for(I j=0;j<16;j+=4)for(I i=0;i<N;i+=2){V a=ld(&Y[j][i]),b=ld(&Y[j+1][i]),c=ld(&Y[j+2][i]),d=ld(&Y[j+3][i]),e=add(a,b),f=sub(a,b),h=add(c,d),k=sub(c,d);st(&W[j][i],add(e,h));st(&W[j+1][i],add(f,k));st(&W[j+2][i],sub(e,h));st(&W[j+3][i],sub(f,k));}
  V qr=sp(.25);
  for(I i=0;i<N;i++){D a=.25*FM[i],b=.25*(lS[i]*FS[i]);XN[i]=(a+b)*lG[i];XF[i]=(a-b)*lG[i];}
  for(I j=0;j<4;j++){for(I i=0;i<N;i+=2){V a=ld(&W[j][i]),b=ld(&W[j+4][i]),c=ld(&W[j+8][i]),d=ld(&W[j+12][i]),e=add(a,b),f=sub(a,b),h=add(c,d),k=sub(c,d);st(&W[j][i],mul(add(e,h),qr));st(&W[j+4][i],mul(add(f,k),qr));st(&W[j+8][i],mul(sub(e,h),qr));st(&W[j+12][i],mul(sub(f,k),qr));}}
  if(von){ // the velvet feedback matrix instead (H, delays, H, delays, H), blended while it is switched; VS = {mix, target, step}, von - 1 = its clock
    D*vs=(D*)q[5];I vl=q[4],vm=vl-1,t=von-1;for(I j=0;j<16;j++)for(I i=0;i<N;i++)Z[j][i]=Y[j][i];had(Z,N,.25);
    for(I c=0;c<2;c++){D*b=c?(D*)q[1]:(D*)q[0];const I*d=c?(I*)q[3]:(I*)q[2];for(I j=0;j<16;j++){put(b+j*vl,vm,t,Z[j],N);get(Z[j],b+j*vl,vm,t-d[j],N);}had(Z,N,.25);}
    D m=vs[0];if(m==1.0&&vs[1]==1.0){for(I j=0;j<16;j++)for(I i=0;i<N;i++)W[j][i]=Z[j][i];}
    else{for(I i=0;i<N;i++){if(m<vs[1]){m+=vs[2];m=m<1?m:1;}else if(m>vs[1]){m-=vs[2];m=m>0?m:0;}for(I j=0;j<16;j++)W[j][i]=m*Z[j][i]+(1.0-m)*W[j][i];}vs[0]=m;
      if(m==0.0)for(I k=0;k<16*vl;k++)((D*)q[0])[k]=((D*)q[1])[k]=0;}
  }
  for(I j=0;j<16;j++){I s3=par(3&j),s10=par(10&j);const D*R u=s3==s10?XN:XF;D s=s3?-1.0:1.0;D*R r=fb+j*L;const D*R w=W[j];for(I i=0;i<N;i++)r[(n+i)&fm]=w[i]+(s*u[i]+(((n+i)&1)?1e-18:-1e-18));}
}
X void kernel(I*p,I n,I lc,I N){
  const D*prm=DP(PRM);const I*P=IP(PIX);const I*E=IP(EIX);
  enum{aSmooth,aLowM,aLowS,aHf,pPre,dThr,dSlope,apG,modD,aEf,aEs,aDa,aDr,smear,aFlp,umDepth,umThr,umSlope,umAtt,umSp,extD,nb0,nb1,na1,fb0,fb1,fa1,erG,lateG,airG,duckD,lateS,extG};
#define Q(k) prm[P[k]]
  D*sm=DP(SMB),*ss=DP(SSB);I mk_=p[SMMASK];D*g=DP(GAIN);const D*inL=DP(IN_L),*inR=DP(IN_R);
  D*lpst=DP(LPST),*est=DP(ENVST);const I plus=p[PLUS];
  {D a=Q(aSmooth),alm=Q(aLowM),als=Q(aLowS),thr=Q(dThr),slo=Q(dSlope),ef=Q(aEf),es=Q(aEs),da=Q(aDa),dr=Q(aDr);D lpM=lpst[0],lpS=lpst[1],envF=est[0],envS=est[1],duck=est[2];
   I still=1;for(I k=0;k<7;k++)if(g[k]+a*(prm[k]-g[k])!=g[k])still=0;
   for(I i=0;i<N;i++){if(!still)for(I k=0;k<7;k++)g[k]+=a*(prm[k]-g[k]);
    eG[i]=g[P[erG]];lG[i]=g[P[lateG]];aG[i]=g[P[airG]];lS[i]=g[P[lateS]];xG[i]=g[P[extG]];
    D xl=inL[i],xr=inR[i],m=.5*(xl+xr),s=.5*(xl-xr);M[i]=m;lpM+=alm*(m-lpM);lpS+=als*(s-lpS);D mh=m-lpM,sh=s-lpS,pw=mh*mh+sh*sh;envF+=ef*(pw-envF);envS+=es*(pw-envS);
    D tt=(envF/(envS+1e-12)-thr)*slo;tt=tt<0?0:tt>1?1:tt;D tg=1.0-g[P[duckD]]*tt;duck+=(tg<duck?da:dr)*(tg-duck);SM[i]=mh*duck;SS[i]=sh*duck;sm[(n+i)&mk_]=SM[i];ss[(n+i)&mk_]=SS[i];}
   lpst[0]=lpM;lpst[1]=lpS;est[0]=envF;est[1]=envS;est[2]=duck;}
  for(I i=0;i<N;i++)OL[i]=OR[i]=0;
  enum{DN,DF,TP,PC,PC2,TP2,AW,NB0,NB1,NA1,FB0,FB1,FA1,GN,GF,GS,SIDE};
  D*er=DP(ERST),*ers=DP(ERSS);
  for(I k=0;k<18;k++){const D*t=DP(ERTAB)+k*17;
#define T(k) t[E[k]]
    D dn=T(DN),df=T(DF),tp=T(TP),pc=T(PC),nrm=1.0;I in0=n-(I)dn;get(XN,sm,mk_,in0,N);for(I i=0;i<N;i++)XF[i]=0;tap(XF,sm,mk_,n-df,1.0,N);
    if(pc>0){D pc2=T(PC2);tap(XN,sm,mk_,n-dn-tp,pc,N);tap(XF,sm,mk_,n-df-tp,pc,N);
      if(pc2>0){D tp2=T(TP2),pp=pc*pc2;nrm=1.0/((1.0+pc)*(1.0+pc2));tap(XN,sm,mk_,n-dn-tp2,pc2,N);tap(XN,sm,mk_,n-dn-tp-tp2,pp,N);tap(XF,sm,mk_,n-df-tp2,pc2,N);tap(XF,sm,mk_,n-df-tp-tp2,pp,N);}
      else nrm=1.0/(1.0+pc);}
    D aw=T(AW),gs=T(GS);V b0=mk(T(NB0),T(FB0)),b1=mk(T(NB1),T(FB1)),a1=mk(T(NA1),T(FA1)),gg=mk(T(GN),T(GF)),vaw=sp(aw),vn=sp(nrm);D*e=er+6*k;V s0=mk(e[0],e[1]),s2=mk(e[2],e[4]),s3=mk(e[3],e[5]);
    I right=T(SIDE)>0;D*on=right?OR:OL,*of=right?OL:OR;D sg=right?-1.0:1.0;get(XS,ss,mk_,in0,N);
    if(plus){D z=ers[k];for(I i=0;i<N;i++){z+=aw*(XS[i]*gs-z);XS[i]=z*sg;}ers[k]=z;}else{D q=gs*sg;for(I i=0;i<N;i++)XS[i]*=q;}
    for(I i=0;i<N;i++){V x=mul(mk(XN[i],XF[i]),vn);s0=add(s0,mul(vaw,sub(x,s0)));V y=sub(add(mul(b0,s0),mul(b1,s2)),mul(a1,s3));s2=s0;s3=y;y=mul(y,gg);on[i]+=wasm_f64x2_extract_lane(y,0)+XS[i];of[i]+=wasm_f64x2_extract_lane(y,1)-XS[i];}
    e[0]=wasm_f64x2_extract_lane(s0,0);e[1]=wasm_f64x2_extract_lane(s0,1);e[2]=e[0];e[4]=e[1];e[3]=wasm_f64x2_extract_lane(s3,0);e[5]=wasm_f64x2_extract_lane(s3,1);}
  for(I i=0;i<N;i++){OL[i]*=eG[i];OR[i]*=eG[i];}
  if(Q(smear)>0)for(I j=0;j<4;j++)ap(DP(SPB)+j*p[SPSTR],IP(SPLEN)[j],n,Q(smear),j<2?OL:OR,N);
  I pre=(I)Q(pPre);get(FM,sm,mk_,n-pre,N);get(FS,ss,mk_,n-pre,N);
  for(I j=0;j<8;j++)ap(DP(APB)+j*p[APSTR],IP(APLEN)[j],n,Q(apG),j<4?FM:FS,N);
  I L=p[FDNLEN],fm=L-1;const I von=p[VON];D*fb=DP(FDNB),*dly=DP(FDNDLY),*flp=DP(FDNLP),*ph=DP(LFOPH),*off=DP(LFOOFF),*ld_=DP(LFOD);const D*gb=DP(FDNGB),*ga=DP(FDNA),*inc=DP(LFOINC);D af=Q(aFlp),md=Q(modD);
  for(I i0=0;i0<N;){I h=(lc+i0)&15,i1=i0+16-h;if(i1>N)i1=N;
    if(h==0)for(I j=0;j<16;j++){ph[j]+=inc[j]*16;ph[j]-=flo(ph[j]);D v=md*sin1(ph[j]);if(plus)ld_[j]=(v-off[j])/16;else{off[j]=v;ld_[j]=0;}}
    for(I j=0;j<16;j++){const D*R r=fb+j*L;D lp=flp[j],A=gb[j],B=ga[j];D*R y=Y[j];
      if(plus){D o=off[j],d=ld_[j];for(I i=i0;i<i1;i++){o+=d;D rd=n+i-(dly[j]+o),f=flo(rd),fr=rd-f;I q=(I)(long long)f;D c0=-fr*(fr-1)*(fr-2)*(1.0/6),c1=(fr+1)*(fr-1)*(fr-2)*.5,c2=-(fr+1)*fr*(fr-2)*.5,c3=(fr+1)*fr*(fr-1)*(1.0/6);
          D v=c0*r[(q-1)&fm]+c1*r[q&fm]+c2*r[(q+1)&fm]+c3*r[(q+2)&fm];lp+=af*(v-lp);y[i]=A*v+B*lp;}off[j]=o;}
      else{D rd=n+i0-(dly[j]+off[j]),f=flo(rd),fr=rd-f;I q=((I)(long long)f-1)&fm;D c0=-fr*(fr-1)*(fr-2)*(1.0/6),c1=(fr+1)*(fr-1)*(fr-2)*.5,c2=-(fr+1)*fr*(fr-2)*.5,c3=(fr+1)*fr*(fr-1)*(1.0/6);I m=i1-i0;D v[16];
        if(q+m+3<=L){const D*R b=r+q;for(I i=0;i<m;i++)v[i]=c0*b[i]+c1*b[i+1]+c2*b[i+2]+c3*b[i+3];}else for(I i=0;i<m;i++)v[i]=c0*r[(q+i)&fm]+c1*r[(q+i+1)&fm]+c2*r[(q+i+2)&fm]+c3*r[(q+i+3)&fm];
        for(I i=0;i<m;i++){lp+=af*(v[i]-lp);y[i0+i]=A*v[i]+B*lp;}}
      flp[j]=lp;}
    i0=i1;}
  mix16(n,N,fb,L,von,von?p+V1:0);
  {D a=Q(aHf),hm=lpst[2],hs=lpst[3];D*hl=DP(HLB),*hr=DP(HRB);I m=p[HFMASK];
   for(I i=0;i<N;i++){hm+=a*(SM[i]-hm);hs+=a*(SS[i]-hs);D u=SM[i]-hm,v=SS[i]-hs;hl[(n+i)&m]=u+v;hr[(n+i)&m]=u-v;}lpst[2]=hm;lpst[3]=hs;
   for(I i=0;i<N;i++)XN[i]=XF[i]=0;const D*al=DP(AIRL),*ar=DP(AIRR);
   for(I k=0;k<28;k++)for(I c=0;c<2;c++){const D*a=c?ar:al;const D*R b=c?hr:hl;D*R y=c?XF:XN;I i0=(n-(I)a[2*k])&m;D gk=a[2*k+1];if(i0+N-1<=m){const D*R q=b+i0;for(I i=0;i<N;i++)y[i]+=gk*q[i];}else for(I i=0;i<N;i++)y[i]+=gk*b[(i0+i)&m];}
   for(I i=0;i<N;i++){WL[i]+=XN[i]*aG[i];WR[i]+=XF[i]*aG[i];}}
  if(Q(umDepth)>0){D dep=Q(umDepth),thr=Q(umThr),slo=Q(umSlope),att=Q(umAtt),s1=Q(umSp),s2=s1*s1;D*lp=DP(UMLP),*en=DP(UMENV),*ug=DP(UMG);
   for(I j=0;j<5;j++){D a=DP(UMALPHA)[j],l0=lp[j];V v=mk(lp[5+j],lp[10+j]),va=sp(a);for(I i=0;i<N;i++){l0+=a*(M[i]-l0);v=add(v,mul(va,sub(mk(WL[i],WR[i]),v)));LM[j][i]=l0;LL[j][i]=wasm_f64x2_extract_lane(v,0);LR[j][i]=wasm_f64x2_extract_lane(v,1);}lp[j]=l0;lp[5+j]=wasm_f64x2_extract_lane(v,0);lp[10+j]=wasm_f64x2_extract_lane(v,1);}
   for(I j=0;j<6;j++){D fa=DP(UMAF)[j],sa=DP(UMAS)[j],re=DP(UMREL)[j],e0=en[2*j],e1=en[2*j+1],gg=ug[j];const D*a=j<5?LM[j]:M;
     for(I i=0;i<N;i++){D bd=a[i]-(j>0?LM[j-1][i]:0.0),q=bd*bd;e0+=fa*(q-e0);e1+=sa*(q-e1);XN[i]=e0;XF[i]=e1;}
     for(I i=0;i<N;i++){D t=(XN[i]/(XF[i]+1e-14)-thr)*slo;t=t<0?0:t;T2[j][i]=t>1?1:t;}
     for(I i=0;i<N;i++){D te=T2[j][i];if(j>0){D r=s1*T2[j-1][i];te=r>te?r:te;}if(j>1){D r=s2*T2[j-2][i];te=r>te?r:te;}D tg=1.0-dep*te;gg+=(tg<gg?att:re)*(tg-gg);UG[j][i]=gg;}
     en[2*j]=e0;en[2*j+1]=e1;ug[j]=gg;}
   for(I i=0;i<N;i++){D gl=UG[5][i];WL[i]*=gl;WR[i]*=gl;}
   for(I j=0;j<5;j++)for(I i=0;i<N;i++){D dg=UG[j][i]-UG[j+1][i];WL[i]+=dg*LL[j][i];WR[i]+=dg*LR[j][i];}}
  {D*dl=DP(DIRL),*dr=DP(DIRR),*x=DP(EXTST);I m=p[DIRMASK];D ed=Q(extD),n0=Q(nb0),n1=Q(nb1),q1=Q(na1),f0=Q(fb0),f1=Q(fb1),g1=Q(fa1);D*oL=DP(OUT_L),*oR=DP(OUT_R),*wL=DP(WET_L),*wR=DP(WET_R);D z=n-ed,f=flo(z),fr=z-f;I b=(I)(long long)f;
   for(I i=0;i<N;i++){D xl=inL[i],xr=inR[i];dl[(n+i)&m]=xl;dr[(n+i)&m]=xr;D nl=n0*xl+n1*x[0]-q1*x[1];x[0]=xl;x[1]=nl;D nr=n0*xr+n1*x[2]-q1*x[3];x[2]=xr;x[3]=nr;
    D dx=dl[(b+i)&m]*(1-fr)+dl[(b+i+1)&m]*fr,dy=dr[(b+i)&m]*(1-fr)+dr[(b+i+1)&m]*fr;D fl=f0*dy+f1*x[4]-g1*x[5];x[4]=dy;x[5]=fl;D f2=f0*dx+f1*x[6]-g1*x[7];x[6]=dx;x[7]=f2;D ol=xl,or=xr,e=xG[i];
    if(e>1e-9){D nr_=1.0/sq(.5*(1+e)*(1+e)+.5*(1+e*e));ol=(xl+e*(nl-xl)+e*fl)*nr_;or=(xr+e*(nr-xr)+e*f2)*nr_;}
    oL[i]=ol+OL[i];oR[i]=or+OR[i];wL[i]=WL[i];wR[i]=WR[i];}}
}
// late-field coherence FIR, first partition: rings of 2B
X void coh(const D*hm,const D*hs,D*rm,D*rs,D*c0,D*c1,const D*t0,const D*t1,I pos,I r,I hb,const D*wl,const D*wr,D*oL,D*oR,I n){
  for(I i=0;i<n;i++){D m=.5*(wl[i]+wr[i]),s=.5*(wl[i]-wr[i]);rm[pos]=rm[pos+128]=m;rs[pos]=rs[pos+128]=s;c0[r+i]=m;c1[r+i]=s;const D*a=rm+pos+128,*b=rs+pos+128;
    V x0=sp(0),x1=x0,y0=x0,y1=x0;I k=0;for(;k+3<hb;k+=4){V u=ld(a-k-1),v=ld(a-k-3),p=ld(b-k-1),q=ld(b-k-3);
      x0=add(x0,mul(ld(hm+k),wasm_i64x2_shuffle(u,u,1,0)));x1=add(x1,mul(ld(hm+k+2),wasm_i64x2_shuffle(v,v,1,0)));y0=add(y0,mul(ld(hs+k),wasm_i64x2_shuffle(p,p,1,0)));y1=add(y1,mul(ld(hs+k+2),wasm_i64x2_shuffle(q,q,1,0)));}
    x0=add(x0,x1);y0=add(y0,y1);D ym=t0[r+i]+wasm_f64x2_extract_lane(x0,0)+wasm_f64x2_extract_lane(x0,1),ys=t1[r+i]+wasm_f64x2_extract_lane(y0,0)+wasm_f64x2_extract_lane(y0,1);
    for(;k<hb;k++){ym+=hm[k]*a[-k];ys+=hs[k]*b[-k];}
    oL[i]+=ym+ys;oR[i]+=ym-ys;if(++pos==128)pos=0;}
}
// one virtual speaker: shared sections -> ring -> two delays -> the ears' own sections side by side
static D tA[1024],tB[1024];
X void speaker(const D*x,I n,const D*cs,I cr,D*cz,D*ring,I mask,I S,D dl0,D dl1,D dr0,D dr1,const D*es,I er_,D*ez,D*gn,D*oL,D*oR){
  for(I i=0;i<n;i++)tA[i]=x[i];
  for(I s=0;s<cr;s++){const D*c=cs+6*s;D z0=cz[2*s],z1=cz[2*s+1];for(I i=0;i<n;i++){D v=tA[i],o=c[0]*v+z0;z0=c[1]*v-c[4]*o+z1;z1=c[2]*v-c[5]*o;tA[i]=o;}cz[2*s]=z0;cz[2*s+1]=z1;}
  for(I i=0;i<n;i++)ring[(S+i)&mask]=tA[i];
  for(I e=0;e<2;e++){D d0=e?dr0:dl0,d1=e?dr1:dl1;D*R y=e?tB:tA;
    if(d0==d1){D q=-(d0+2.0),q0=flo(q),f=q-q0;D cm=-f*(f-1)*(f-2)*(1.0/6),c0=(f+1)*(f-1)*(f-2)*.5,c1=-(f+1)*f*(f-2)*.5,c2=(f+1)*f*(f-1)*(1.0/6);I b=(S+(I)q0-1)&mask;
      if(b+n+2<=mask){const D*R r=ring+b;for(I i=0;i<n;i++)y[i]=cm*r[i]+c0*r[i+1]+c1*r[i+2]+c2*r[i+3];}else for(I i=0;i<n;i++)y[i]=cm*ring[(b+i)&mask]+c0*ring[(b+i+1)&mask]+c1*ring[(b+i+2)&mask]+c2*ring[(b+i+3)&mask];}
    else for(I i=0;i<n;i++){D d=d0+(d1-d0)*((i+1)/(D)n)+2.0,q=i-d,q0=flo(q),f=q-q0;I b=S+(I)q0;D cm=-f*(f-1)*(f-2)*(1.0/6),c0=(f+1)*(f-1)*(f-2)*.5,c1=-(f+1)*f*(f-2)*.5,c2=(f+1)*f*(f-1)*(1.0/6);y[i]=cm*ring[(b-1)&mask]+c0*ring[b&mask]+c1*ring[(b+1)&mask]+c2*ring[(b+2)&mask];}}
  I s=0;
#define SEC(k,v,o) V o=add(mul(c##k##0,v),z##k##0);z##k##0=add(sub(mul(c##k##1,v),mul(c##k##4,o)),z##k##1);z##k##1=sub(mul(c##k##2,v),mul(c##k##5,o));
#define LDS(k) const D*q##k=es+12*(s+k);V c##k##0=ld(q##k),c##k##1=ld(q##k+2),c##k##2=ld(q##k+4),c##k##4=ld(q##k+8),c##k##5=ld(q##k+10),z##k##0=ld(ez+4*(s+k)),z##k##1=ld(ez+4*(s+k)+2);
#define STS(k) st(ez+4*(s+k),z##k##0);st(ez+4*(s+k)+2,z##k##1);
  for(;s+3<=er_;s+=3){LDS(0)LDS(1)LDS(2)for(I i=0;i<n;i++){V v=mk(tA[i],tB[i]);SEC(0,v,a)SEC(1,a,b)SEC(2,b,c)tA[i]=wasm_f64x2_extract_lane(c,0);tB[i]=wasm_f64x2_extract_lane(c,1);}STS(0)STS(1)STS(2)}
  for(;s+2<=er_;s+=2){LDS(0)LDS(1)for(I i=0;i<n;i++){V v=mk(tA[i],tB[i]);SEC(0,v,a)SEC(1,a,b)tA[i]=wasm_f64x2_extract_lane(b,0);tB[i]=wasm_f64x2_extract_lane(b,1);}STS(0)STS(1)}
  for(;s<er_;s++){LDS(0)for(I i=0;i<n;i++){V v=mk(tA[i],tB[i]);SEC(0,v,a)tA[i]=wasm_f64x2_extract_lane(a,0);tB[i]=wasm_f64x2_extract_lane(a,1);}STS(0)}
  D g=gn[0],t=gn[1];if(g==t)for(I i=0;i<n;i++){oL[i]+=g*tA[i];oR[i]+=g*tB[i];}
  else{D at=t<0?-t:t;for(I i=0;i<n;i++){if(g!=t){g+=(t-g)*.01;D e=t-g;if((e<0?-e:e)<1e-9*at+1e-30)g=t;}oL[i]+=g*tA[i];oR[i]+=g*tB[i];}gn[0]=g;}
}
// complex FFT, two radix-2 stages per pass; tw: for q = 1 (2), 4 .. : w1r[q] w1i[q] w2r[q] w2i[q] w3r[q] w3i[q]
X void fft(D*R re,D*R im,I n,const I*rev,const D*tw,I inv){
  for(I i=0;i<n;i++){I j=rev[i];if(i<j){D t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t;}}
  I q=1;if(__builtin_ctz(n)&1){for(I i=0;i<n;i+=2){D ar=re[i],ai=im[i],br=re[i+1],bi=im[i+1];re[i]=ar+br;im[i]=ai+bi;re[i+1]=ar-br;im[i+1]=ai-bi;}q=2;}
  D sg=inv?-1.0:1.0;V vs=sp(sg);
  for(;q<n;q*=4){const D*w1r=tw,*w1i=tw+q,*w2r=tw+2*q,*w2i=tw+3*q,*w3r=tw+4*q,*w3i=tw+5*q;tw+=6*q;
    for(I a=0;a<n;a+=4*q){D*r0=re+a,*r1=r0+q,*r2=r1+q,*r3=r2+q,*i0=im+a,*i1=i0+q,*i2=i1+q,*i3=i2+q;
      if(q==1){D x0=r0[0],y0=i0[0],x1=r1[0],y1=i1[0],x2=r2[0],y2=i2[0],x3=r3[0],y3=i3[0],pr=x0+x1,pi=y0+y1,mr=x0-x1,mi=y0-y1,sr=x2+x3,si=y2+y3,dr=sg*(x2-x3),di=sg*(y2-y3);r0[0]=pr+sr;i0[0]=pi+si;r1[0]=mr+di;i1[0]=mi-dr;r2[0]=pr-sr;i2[0]=pi-si;r3[0]=mr-di;i3[0]=mi+dr;continue;}
      for(I k=0;k<q;k+=2){V a1=ld(w1r+k),b1=mul(vs,ld(w1i+k)),a2=ld(w2r+k),b2=mul(vs,ld(w2i+k)),a3=ld(w3r+k),b3=mul(vs,ld(w3i+k));
        V x0=ld(r0+k),y0=ld(i0+k),ar=ld(r1+k),ai=ld(i1+k),br=ld(r2+k),bi=ld(i2+k),cr=ld(r3+k),ci=ld(i3+k);
        V x1=sub(mul(ar,a2),mul(ai,b2)),y1=add(mul(ar,b2),mul(ai,a2)),x2=sub(mul(br,a1),mul(bi,b1)),y2=add(mul(br,b1),mul(bi,a1)),x3=sub(mul(cr,a3),mul(ci,b3)),y3=add(mul(cr,b3),mul(ci,a3));
        V pr=add(x0,x1),pi=add(y0,y1),mr=sub(x0,x1),mi=sub(y0,y1),sr=add(x2,x3),si=add(y2,y3),dr=mul(vs,sub(x2,x3)),di=mul(vs,sub(y2,y3));
        st(r0+k,add(pr,sr));st(i0+k,add(pi,si));st(r1+k,add(mr,di));st(i1+k,sub(mi,dr));st(r2+k,sub(pr,sr));st(i2+k,sub(pi,si));st(r3+k,sub(mr,di));st(i3+k,add(mi,dr));}}}
}
static D E_[2048],T_[1024],pwP;
X D*powE(void){return E_;} X D*powT(void){return T_;} X void powSet(D p){pwP=p;}
static inline D pw(D x){union{D d;unsigned long long u;}v;v.d=x;I e=v.u>>52,i=(v.u>>42)&1023;v.u=(v.u&0xfffffffffffffULL)|0x3ff0000000000000ULL;D c=1.0+(i+.5)/1024,r=(v.d-c)/c;return E_[e]*T_[i]*(1.0+pwP*r*(1.0+.5*r*(pwP-1.0)*(1.0+r*(pwP-2.0)*(1.0/3))));}
static void sm3(D*a,I nb){D p=a[0];for(I k=1;k<nb-1;k++){D c=a[k];a[k]=.25*p+.5*c+.25*a[k+1];p=c;}}
static D ka[4097],kbr[4097],kbi[4097],kcr[4097],kci[4097],kd[4097],gv_[4097],pl[4097],pr_[4097],pv[4097],wg[4097],s0_[4097],s1_[4097],A0r[4097],A0i[4097],A1r[4097],A1i[4097],Dlr[4097],Dli[4097],Drr[4097],Dri[4097];
// the split of one frame: zr / zi = spectrum of L + iR in, components out (ambience L / R: c6..c9, centre: c4, c5)
X void split(const D*R zr,const D*R zi,I N,D*R S0,D*R S1,D*R S2,D*R Si,const D*R lg,D a,D gam,D guard,D flo_,D ctr,D*R c4,D*R c5,D*R c6,D*R c7,D*R c8,D*R c9,D*R xlr,D*R xli,D*R xrr,D*R xri){
  I nb=N/2+1;D b1=1.0-a;
  for(I k=0;k<nb;k++){I k2=(N-k)&(N-1);D Zr=zr[k],Zi=zi[k],Wr=zr[k2],Wi=zi[k2];xlr[k]=.5*(Zr+Wr);xli[k]=.5*(Zi-Wi);xrr[k]=.5*(Zi+Wi);xri[k]=-.5*(Zr-Wr);}
  for(I k=0;k<nb;k++){D lr=xlr[k],li=xli[k],rr=xrr[k],ri=xri[k],p1=lr*lr+li*li,p2=rr*rr+ri*ri;pl[k]=p1;pr_[k]=p2;pv[k]=S0[k]+S1[k];S0[k]=a*S0[k]+b1*p1;S1[k]=a*S1[k]+b1*p2;S2[k]=a*S2[k]+b1*(lr*rr+li*ri);Si[k]=a*Si[k]+b1*(li*rr-lr*ri);}
  for(I k=0;k<nb;k++){D L=S0[k],Rr=S1[k],cr=S2[k],ci=Si[k],cl=cr*cr+ci*ci,mn=L<Rr?L:Rr;D sa=.5*((L+Rr)-sq((L-Rr)*(L-Rr)+4.0*cl));sa=sa>0?sa:0;sa=sa<.98*mn?sa:.98*mn;D det=L*Rr-cl;det=det>1e-20?det:1e-20;D q=sa/det;ka[k]=q*Rr;kbr[k]=-q*cr;kbi[k]=-q*ci;kcr[k]=-q*cr;kci[k]=q*ci;kd[k]=q*L;}
  if(gam>0)for(I k=0;k<nb;k++){D u=ka[k]>1e-6?ka[k]:1e-6,v=kd[k]>1e-6?kd[k]:1e-6,kl=pw(u),kr=pw(v);kl=kl<4?kl:4;kr=kr<4?kr:4;ka[k]*=kl;kbr[k]*=kl;kbi[k]*=kl;kcr[k]*=kr;kci[k]*=kr;kd[k]*=kr;}
  if(guard>0)for(I k=0;k<nb;k++){D t=((pl[k]+pr_[k])/(pv[k]+1e-20)-1.5)*.5;t=t<0?0:t;t=t>1?1:t;gv_[k]=lg[k]*(1.0-t*guard);}else for(I k=0;k<nb;k++)gv_[k]=lg[k];
  sm3(ka,nb);sm3(kbr,nb);sm3(kbi,nb);sm3(kcr,nb);sm3(kci,nb);sm3(kd,nb);D fl=1.0-flo_;
  for(I k=0;k<nb;k++){D g=gv_[k];D ar=(ka[k]*xlr[k]+kbr[k]*xrr[k]-kbi[k]*xri[k])*g,ai=(ka[k]*xli[k]+kbr[k]*xri[k]+kbi[k]*xrr[k])*g,br=(kcr[k]*xlr[k]-kci[k]*xli[k]+kd[k]*xrr[k])*g,bi=(kcr[k]*xli[k]+kci[k]*xlr[k]+kd[k]*xri[k])*g;
    A0r[k]=ar;A0i[k]=ai;A1r[k]=br;A1i[k]=bi;D m0=sq(ar*ar+ai*ai),m1=sq(br*br+bi*bi);m0=m0>1e-30?m0:1e-30;m1=m1>1e-30?m1:1e-30;D g0=fl*sq(pl[k])/m0,g1=fl*sq(pr_[k])/m1;s0_[k]=g0<1?g0:1;s1_[k]=g1<1?g1:1;}
  sm3(s0_,nb);sm3(s1_,nb);
  for(I k=0;k<nb;k++){D ar=A0r[k]*s0_[k],ai=A0i[k]*s0_[k],br=A1r[k]*s1_[k],bi=A1i[k]*s1_[k];c6[k]=ar;c7[k]=ai;c8[k]=br;c9[k]=bi;D p=xlr[k]-ar,q=xli[k]-ai,r=xrr[k]-br,s=xri[k]-bi;Dlr[k]=p+r;Dli[k]=q+s;D v=2.0*(p*r+q*s)/(p*p+q*q+r*r+s*s+1e-30);v=v>0?v:0;v=v<1?v:1;wg[k]=v*v;}
  sm3(wg,nb);for(I k=0;k<nb;k++){D s=ctr*wg[k]*.5;c4[k]=s*Dlr[k];c5[k]=s*Dli[k];}
}
extern unsigned char __heap_base;X I heap(void){return (I)&__heap_base;}

// ---- partitioned convolution (RoomConv)
X void bitrev(D*R re,D*R im,I n,const I*rev){for(I i=0;i<n;i++){I j=rev[i];if(i<j){D t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t;}}}
// one pass of fft(): size q -> 4q (or the first radix-2 stage, q = 0), groups a0..a1, twiddles k0..k1
X void pass(D*R re,D*R im,I q,const D*tw,I inv,I a0,I a1,I k0,I k1){
  if(q==0){for(I i=a0;i<a1;i+=2){D ar=re[i],ai=im[i],br=re[i+1],bi=im[i+1];re[i]=ar+br;im[i]=ai+bi;re[i+1]=ar-br;im[i+1]=ai-bi;}return;}
  D sg=inv?-1.0:1.0;V vs=sp(sg);const D*w1r=tw,*w1i=tw+q,*w2r=tw+2*q,*w2i=tw+3*q,*w3r=tw+4*q,*w3i=tw+5*q;
  for(I a=a0;a<a1;a+=4*q){D*r0=re+a,*r1=r0+q,*r2=r1+q,*r3=r2+q,*i0=im+a,*i1=i0+q,*i2=i1+q,*i3=i2+q;
    if(q==1){D x0=r0[0],y0=i0[0],x1=r1[0],y1=i1[0],x2=r2[0],y2=i2[0],x3=r3[0],y3=i3[0],pr=x0+x1,pi=y0+y1,mr=x0-x1,mi=y0-y1,sr=x2+x3,si=y2+y3,dr=sg*(x2-x3),di=sg*(y2-y3);r0[0]=pr+sr;i0[0]=pi+si;r1[0]=mr+di;i1[0]=mi-dr;r2[0]=pr-sr;i2[0]=pi-si;r3[0]=mr-di;i3[0]=mi+dr;continue;}
    for(I k=k0;k<k1;k+=2){V a1=ld(w1r+k),b1=mul(vs,ld(w1i+k)),a2=ld(w2r+k),b2=mul(vs,ld(w2i+k)),a3=ld(w3r+k),b3=mul(vs,ld(w3i+k));
      V x0=ld(r0+k),y0=ld(i0+k),ar=ld(r1+k),ai=ld(i1+k),br=ld(r2+k),bi=ld(i2+k),cr=ld(r3+k),ci=ld(i3+k);
      V x1=sub(mul(ar,a2),mul(ai,b2)),y1=add(mul(ar,b2),mul(ai,a2)),x2=sub(mul(br,a1),mul(bi,b1)),y2=add(mul(br,b1),mul(bi,a1)),x3=sub(mul(cr,a3),mul(ci,b3)),y3=add(mul(cr,b3),mul(ci,a3));
      V pr=add(x0,x1),pi=add(y0,y1),mr=sub(x0,x1),mi=sub(y0,y1),sr=add(x2,x3),si=add(y2,y3),dr=mul(vs,sub(x2,x3)),di=mul(vs,sub(y2,y3));
      st(r0+k,add(pr,sr));st(i0+k,add(pi,si));st(r1+k,add(mr,di));st(i1+k,sub(mi,dr));st(r2+k,sub(pr,sr));st(i2+k,sub(pi,si));st(r3+k,sub(mr,di));st(i3+k,add(mi,dr));}}
}
typedef float F;
// spectrum of L + iR -> the two channels' spectra (32 bit, re im re im ..), sums cleared
X void cfwd(const D*R zr,const D*R zi,I P,F*R xl,F*R xr,F*R yl,F*R yr){I M=2*P;
  for(I k=0;k<=P;k++){I j=(M-k)&(M-1);D ar=zr[k],ai=zi[k],br=zr[j],bi=-zi[j];xl[2*k]=.5*(ar+br);xl[2*k+1]=.5*(ai+bi);xr[2*k]=.5*(ai-bi);xr[2*k+1]=-.5*(ar-br);}
  for(I k=0;k<2*P+2;k++)yl[k]=yr[k]=0;}
#define fl(p) wasm_v128_load(p)
#define fa wasm_f32x4_add
#define fm_ wasm_f32x4_mul
#define SW(v) wasm_i32x4_shuffle(v,v,1,0,3,2)
// partitions j0..j1-1; mode 0: 2 x 2, 1: no cross paths (EQ), 2: only the left input (the centre loudspeaker)
X void cmac(const F*fd,const F*H,I head,I n,I P,I j0,I j1,F*yl,F*yr,I mode){
  I K2=2*P+2;const V sgn=wasm_f32x4_make(-1,1,-1,1);
  for(I j=j0;j<j1;j++){I sl=(head+j)%n;const F*xL=fd+sl*2*K2,*xR=xL+K2,*a=H+j*4*K2,*b=a+K2,*c=b+K2,*d=c+K2;
    for(I k=0;k<2*P;k+=4){V x=fl(xL+k),xr=wasm_i32x4_shuffle(x,x,0,0,2,2),xi=fm_(wasm_i32x4_shuffle(x,x,1,1,3,3),sgn),h=fl(a+k),l=fl(yl+k),r=fl(yr+k);
      l=fa(l,fa(fm_(xr,h),fm_(xi,SW(h))));
      if(mode!=1){h=fl(b+k);r=fa(r,fa(fm_(xr,h),fm_(xi,SW(h))));}
      if(mode!=2){x=fl(xR+k);xr=wasm_i32x4_shuffle(x,x,0,0,2,2);xi=fm_(wasm_i32x4_shuffle(x,x,1,1,3,3),sgn);h=fl(d+k);r=fa(r,fa(fm_(xr,h),fm_(xi,SW(h))));
        if(mode==0){h=fl(c+k);l=fa(l,fa(fm_(xr,h),fm_(xi,SW(h))));}}
      wasm_v128_store(yl+k,l);wasm_v128_store(yr+k,r);}
    I k=2*P;D ar=xL[k],ai=xL[k+1],br=xR[k],bi=xR[k+1]; // the last bin
    yl[k]+=ar*a[k]-ai*a[k+1];yl[k+1]+=ar*a[k+1]+ai*a[k];
    if(mode!=1){yr[k]+=ar*b[k]-ai*b[k+1];yr[k+1]+=ar*b[k+1]+ai*b[k];}
    if(mode!=2){yr[k]+=br*d[k]-bi*d[k+1];yr[k+1]+=br*d[k+1]+bi*d[k];}
    if(mode==0){yl[k]+=br*c[k]-bi*c[k+1];yl[k+1]+=br*c[k+1]+bi*c[k];}}
}
X void cinv(const F*R yl,const F*R yr,I P,D*R zr,D*R zi){I M=2*P;
  for(I k=0;k<=P;k++){D lr=yl[2*k],li=yl[2*k+1],rr=yr[2*k],ri=yr[2*k+1];zr[k]=lr-ri;zi[k]=li+rr;}
  for(I k=1;k<P;k++){D lr=yl[2*k],li=yl[2*k+1],rr=yr[2*k],ri=yr[2*k+1];zr[M-k]=lr+ri;zi[M-k]=rr-li;}}
X void cout(const D*R z,I P,D*R o){D s=1.0/(2*P);for(I i=0;i<P;i++)o[i]=z[P+i]*s;}
// the centre loudspeaker's split (CenterUpmix): spectrum of L + iR -> C = g (L + R) / 2, half a spectrum in cr / ci
static D g9[1025];
X void csplit(const D*R zr,const D*R zi,I N,D*R pll,D*R prr,D*R pr_,D*R pi_,const D*R lo,D a,D str,D*R cr,D*R ci){I nb=N/2+1;D b=1.0-a;
  for(I k=0;k<nb;k++){I j=(N-k)&(N-1);D ar=zr[k],ai=zi[k],br=zr[j],bi=zi[j],Lr=.5*(ar+br),Li=.5*(ai-bi),Rr=.5*(ai+bi),Ri=-.5*(ar-br);
    pll[k]=a*pll[k]+b*(Lr*Lr+Li*Li);prr[k]=a*prr[k]+b*(Rr*Rr+Ri*Ri);pr_[k]=a*pr_[k]+b*(Lr*Rr+Li*Ri);pi_[k]=a*pi_[k]+b*(Li*Rr-Lr*Ri);cr[k]=Lr+Rr;ci[k]=Li+Ri;}
  for(I k=0;k<nb;k++){D c=sq(pll[k]*prr[k]),u=pll[k]+prr[k],n=pr_[k]>0?pr_[k]:0,q=n/(c>1e-20?c:1e-20)*(2.0*c/(u>1e-20?u:1e-20));q=q>0?q:0;q=q<1?q:1;g9[k]=q*q;}
  for(I k=0;k<nb;k++){D t=str*((k>0?g9[k-1]:0)+g9[k]+(k<nb-1?g9[k+1]:0))/3.0*lo[k];t=t>0?t:0;t=t<1?t:1;cr[k]*=.5*t;ci[k]*=.5*t;}
  ci[0]=ci[nb-1]=0;}
// ---- AIR 9: everything of Air9Pure._blk before the two convolutions (128 samples)
enum{J_L,J_R,J_WL,J_WR,J_M,J_S,J_SM,J_SS,J_SMM,J_HL,J_HR,J_HFM,J_AP,J_APL,J_APS,J_FB,J_FL,J_DLY,J_LP,J_PH,J_OFF,J_LD,J_INC,J_GB,J_GA,J_ADL,J_AGL,J_ADR,J_AGR,J_ULP,J_UE,J_UG,J_UA,J_AF,J_AS,J_RE,J_ST,J_C,J_BQ,J_LAG,J_CLAG,J_CUB,J_VON,J_VT};
static D exp1(D x){D t=1,s=1;for(I k=1;k<16;k++){t*=x/k;s+=t;}return s;}   // |x| < 0.6
static inline D sbq(const D*c,D*z,D x){D y=c[0]*x+z[0];z[0]=c[1]*x-c[3]*y+z[1];z[1]=c[2]*x-c[4]*y;return y;}
X void kernel9(I*p,I n,I lc){const I N=128;
  const D*inL=DP(J_L),*inR=DP(J_R);D*sm=DP(J_SM),*ss=DP(J_SS),*s=DP(J_ST);const D*c=DP(J_C);I m_=p[J_SMM];
  // s: lpM lpS hfM hfS envF envS duck | pL pR uDiff gain cnt rp maxLag | rL[32] rR[32]     c: see _wkSet
  {D lpM=s[0],lpS=s[1],eF=s[4],eS=s[5],du=s[6];const D*bc=DP(J_BQ);D*bz=DP(J_BQ)+10,*cl=DP(J_CLAG),*rL=s+16,*rR=s+48;const I*lag=IP(J_LAG);D adapt=c[0];I cnt=(I)s[11],rp=(I)s[12],mx=(I)s[13];D*wl=DP(J_WL),*wr=DP(J_WR);
   for(I i=0;i<N;i++){D xl=inL[i],xr=inR[i],m=.5*(xl+xr),d=.5*(xl-xr);lpM+=c[1]*(m-lpM);lpS+=c[2]*(d-lpS);D mh=m-lpM,sh=d-lpS,pw=mh*mh+sh*sh;eF+=c[3]*(pw-eF);eS+=c[4]*(pw-eS);
     D tt=(eF/(eS+1e-12)-2.0)/3.0;tt=tt<0?0:tt>1?1:tt;D tg=1.0-c[5]*tt;du+=(tg<du?c[6]:c[7])*(tg-du);D ga=1.0;
     if(adapt>1e-6){D f=sbq(bc+5,bz+2,sbq(bc,bz,xl)),h=sbq(bc+5,bz+6,sbq(bc,bz+4,xr));
       if((cnt&3)==0){rL[rp]=f;rR[rp]=h;I cp=rp-mx;D a=rL[cp&31],b=rR[cp&31];
         if(a*a+b*b>1e-6){s[7]+=c[8]*(a*a-s[7]);s[8]+=c[8]*(b*b-s[8]);D q=0;for(I k=0;k<5;k++){cl[k]+=c[8]*(a*rR[(cp-lag[k])&31]-cl[k]);D v=cl[k]<0?-cl[k]:cl[k];q=v>q?v:q;}
           D w=s[7]-s[8],u=1.0-sq(w*w+4.0*q*q)/(s[7]+s[8]+1e-18);s[9]=u<0?0:u>1?1:u;}
         rp=(rp+1)&31;D ex=(s[9]-.25)/.55;ex=ex<0?0:ex>1?1:ex;s[10]+=c[9]*(exp1(-4.5*adapt*ex/20.0*2.302585092994045684)-s[10]);}
       cnt++;ga=s[10];}
     D x=mh*du*ga,y=sh*du*ga;SM[i]=x;SS[i]=y;wl[i]=x+y;wr[i]=x-y;sm[(n+i)&m_]=x;ss[(n+i)&m_]=y;}
   s[0]=lpM;s[1]=lpS;s[4]=eF;s[5]=eS;s[6]=du;s[11]=cnt&3;s[12]=rp;}
  I pre=(I)c[10];get(FM,sm,m_,n-pre,N);get(FS,ss,m_,n-pre,N);
  for(I j=0;j<8;j++)ap(DP(J_AP)+j*p[J_APS],IP(J_APL)[j],n,.55,j<4?FM:FS,N);
  I L=p[J_FL],fm=L-1;D*fb=DP(J_FB),*dly=DP(J_DLY),*flp=DP(J_LP),*ph=DP(J_PH),*off=DP(J_OFF),*ldd=DP(J_LD);const D*gb=DP(J_GB),*ga=DP(J_GA),*inc=DP(J_INC);D af=c[11],md=c[12];
  for(I i0=0;i0<N;){I h=(lc+i0)&15,i1=i0+16-h;if(i1>N)i1=N;
    if(h==0)for(I j=0;j<16;j++){ph[j]+=inc[j]*16;ph[j]-=flo(ph[j]);ldd[j]=(md*sin1(ph[j])-off[j])/16;}
    for(I j=0;j<16;j+=2){V o=ld(off+j),dd=ld(ldd+j),dl=ld(dly+j),lp=ld(flp+j),A=ld(gb+j),B=ld(ga+j),va=sp(af),one=sp(1),two=sp(2),hf=sp(.5),sx=sp(1.0/6);const D*r0=fb+j*L,*r1=r0+L;
      for(I i=i0;i<i1;i++){o=add(o,dd);V rd=sub(sp(n+i),add(dl,o)),f=wasm_f64x2_floor(rd),fr=sub(rd,f);V qi=wasm_i32x4_trunc_sat_f64x2_zero(f);I a=wasm_i32x4_extract_lane(qi,0),b=wasm_i32x4_extract_lane(qi,1);V v;
        if(p[J_CUB]){V f1=sub(fr,one),f2=sub(fr,two),fp=add(fr,one),t=mul(f1,f2),c0=mul(mul(wasm_f64x2_neg(fr),t),sx),c1=mul(mul(fp,t),hf),u=mul(fp,fr),c2=mul(mul(wasm_f64x2_neg(u),f2),hf),c3=mul(mul(u,f1),sx);
          v=add(add(mul(c0,mk(r0[(a-1)&fm],r1[(b-1)&fm])),mul(c1,mk(r0[a&fm],r1[b&fm]))),add(mul(c2,mk(r0[(a+1)&fm],r1[(b+1)&fm])),mul(c3,mk(r0[(a+2)&fm],r1[(b+2)&fm]))));}
        else v=add(mul(mk(r0[a&fm],r1[b&fm]),sub(one,fr)),mul(mk(r0[(a+1)&fm],r1[(b+1)&fm]),fr));
        lp=add(lp,mul(va,sub(v,lp)));V y=add(mul(A,v),mul(B,lp));Y[j][i]=wasm_f64x2_extract_lane(y,0);Y[j+1][i]=wasm_f64x2_extract_lane(y,1);}
      st(off+j,o);st(flp+j,lp);}
    i0=i1;}
  for(I i=0;i<N;i++){lS[i]=c[13];lG[i]=c[14];}
  mix16(n,N,fb,L,p[J_VON],p+J_VT);
  {D a=c[15],hm=s[2],hs=s[3];D*hl=DP(J_HL),*hr=DP(J_HR);I m=p[J_HFM];for(I i=0;i<N;i++){hm+=a*(SM[i]-hm);hs+=a*(SS[i]-hs);D u=SM[i]-hm,v=SS[i]-hs;hl[(n+i)&m]=u+v;hr[(n+i)&m]=u-v;}s[2]=hm;s[3]=hs;
   for(I i=0;i<N;i++)XN[i]=XF[i]=0;
   for(I k=0;k<28;k++)for(I e=0;e<2;e++){const D*R b=e?hr:hl;D*R y=e?XF:XN;I i0=(n-IP(e?J_ADR:J_ADL)[k])&m;D gk=DP(e?J_AGR:J_AGL)[k];if(i0+N-1<=m){const D*R q=b+i0;for(I i=0;i<N;i++)y[i]+=gk*q[i];}else for(I i=0;i<N;i++)y[i]+=gk*b[(i0+i)&m];}
   for(I i=0;i<N;i++){WL[i]+=XN[i]*c[16];WR[i]+=XF[i]*c[16];}}
  if(c[17]>0){D dep=c[17],s1=c[18],s2=s1*s1,att=c[19];D*lp=DP(J_ULP),*en=DP(J_UE),*ug=DP(J_UG);
   for(I j=0;j<5;j++){V a=sp(DP(J_UA)[j]),x=ld(lp+4*j),w=ld(lp+4*j+2);for(I i=0;i<N;i++){x=add(x,mul(a,sub(mk(inL[i],inR[i]),x)));w=add(w,mul(a,sub(mk(WL[i],WR[i]),w)));if((i&3)==0){LM[j][i]=wasm_f64x2_extract_lane(x,0);LM[j][i+1]=wasm_f64x2_extract_lane(x,1);}LL[j][i]=wasm_f64x2_extract_lane(w,0);LR[j][i]=wasm_f64x2_extract_lane(w,1);}st(lp+4*j,x);st(lp+4*j+2,w);}
   for(I i=0;i<N;i+=4){D pl_=0,pr2=0,r1=0,r2=0;
     for(I j=0;j<6;j++){D a=j<5?LM[j][i]:inL[i],b=j<5?LM[j][i+1]:inR[i],u=a-pl_,v=b-pr2;pl_=a;pr2=b;D q=.5*(u*u+v*v);en[2*j]+=DP(J_AF)[j]*(q-en[2*j]);en[2*j+1]+=DP(J_AS)[j]*(q-en[2*j+1]);
       D t=(en[2*j]/(en[2*j+1]+1e-14)-1.8)*.5;t=t<0?0:t>1?1:t;D te=t,w=s1*r1;te=w>te?w:te;w=s2*r2;te=w>te?w:te;r2=r1;r1=t;D tg=1.0-dep*te;ug[j]+=(tg<ug[j]?att:DP(J_RE)[j])*(tg-ug[j]);}
     D g5=ug[5];for(I i2=i;i2<i+4;i2++){D y=g5*WL[i2],z=g5*WR[i2];for(I j=0;j<5;j++){D dg=ug[j]-ug[j+1];y+=dg*LL[j][i2];z+=dg*LR[j][i2];}WL[i2]=y;WR[i2]=z;}}}
  D*mi=DP(J_M),*si=DP(J_S);for(I i=0;i<N;i++){mi[i]=.5*(WL[i]+WR[i]);si[i]=.5*(WL[i]-WR[i]);}
}
// AIR 9's coherence convolution: spectrum of (mid + i side) -> its delay line, times the filters, back to (YM + i YS)
X void pcoh(D*R re,D*R im,F*fdl,const F*H,I fp,I P){const I N=256;F*x=fdl+fp*1024;
  for(I k=0;k<N;k++){I j=(N-k)&255;x[k]=.5*(re[k]+re[j]);x[256+k]=.5*(im[k]-im[j]);x[512+k]=.5*(im[k]+im[j]);x[768+k]=-.5*(re[k]-re[j]);}
  for(I k=0;k<N;k++)re[k]=im[k]=0;
  for(I q=0;q<P;q++){const F*R y=fdl+((fp-q+P)%P)*1024,*R h=H+q*1024;for(I k=0;k<N;k++){D mr=y[k],mi=y[256+k],sr=y[512+k],si=y[768+k],a=h[k],b=h[256+k],c=h[512+k],d=h[768+k];re[k]+=a*mr-b*mi-(c*si+d*sr);im[k]+=a*mi+b*mr+(c*sr-d*si);}}
}

// ---- Pro 14 v2 (reflections + late field), the tone filter of the wet part, the crossfeed. 32-bit roundings are where the JavaScript has them
static inline V rnd(V v){return wasm_f64x2_promote_low_f32x4(wasm_f32x4_demote_f64x2_zero(v));}   // both lanes to 32 bit and back
static inline V lf2(const F*p){return wasm_f64x2_promote_low_f32x4(wasm_v128_load64_zero(p));}
// y (n values, rounded up to an even count) = ring from index i0 on, len values long
static void rf(D*R y,const F*R b,I len,I i0,I n){if(i0<0)i0+=len;I m=len-i0<n?len-i0:n,i=0;for(;i+2<=m;i+=2)st(y+i,lf2(b+i0+i));for(;i<m;i++)y[i]=b[i0+i];for(;i<n;i++)y[i]=b[i0+i-len];}
static void rtap(D*R y,const D*R b,I mask,I i0,D fr,I n){D g=1.0-fr;i0&=mask;
  if(i0>0&&i0+n<=mask){const D*q=b+i0;V a=sp(g),c=sp(fr);for(I i=0;i<n;i+=2)st(y+i,add(mul(ld(q+i),a),mul(ld(q+i-1),c)));}
  else for(I i=0;i<n;i++)y[i]=b[(i0+i)&mask]*g+b[(i0+i-1)&mask]*fr;}
#define TP(k) ((D*)t[k])
// flags: 1 new reflections (otherwise they are given in eL / eR), 2 late field, 4 "plus", 8 gliding. Returns 1 while the glide goes on
X I p14(const I*t,const D*P,D*S,I n,I fl_){
  static D wl[N_+2],wr[N_+2],xL[N_+2],xR[N_+2],oa[N_+2],ob[N_+2],TS[8][N_],GS[8][N_],rv[8][N_+2],sL[N_+2],sR[N_+2],sm[N_+2],va_[N_+2],vb_[N_+2],vc_[N_+2],q_[N_+2];
  const D*iL=TP(0),*iR=TP(1);D*eL=TP(2),*eR=TP(3),*oL=TP(4),*oR=TP(5);const D*lg=TP(6);I run=0;
  if(fl_&1){
    { V f=mk(S[0],S[1]),s=mk(S[2],S[3]),tw=mk(S[4],S[5]);V aA=sp(P[0]),bA=sp(1.0-P[0]),aR=sp(P[1]),bR=sp(1.0-P[1]),aS=sp(P[2]),bS=sp(1.0-P[2]),one=sp(1.0),z=sp(0.0),se=sp(P[3]),k=sp(0.45);
      for(I i=0;i<n;i++){V a=wasm_f64x2_abs(rnd(mul(rnd(mk(iL[i],iR[i])),sp(0.125)))),u=wasm_f64x2_gt(a,f);
        f=add(mul(wasm_v128_bitselect(aA,aR,u),f),mul(wasm_v128_bitselect(bA,bR,u),a));s=add(mul(aS,s),mul(bS,a));
        V d=wasm_f64x2_max(z,sub(f,s));tw=rnd(wasm_f64x2_min(one,mul(wasm_f64x2_div(d,add(s,sp(1e-5))),sp(2.0))));
        V w=sub(one,mul(mul(tw,se),k));wl[i]=wasm_f64x2_extract_lane(w,0);wr[i]=wasm_f64x2_extract_lane(w,1);}
      st(S,f);st(S+2,s);st(S+4,tw);}
    D*bL=TP(7),*bR=TP(8);I mask=t[9],p=t[10];D*E=TP(11),*tS=E,*gn=E+8,*wg=E+16,*tT=E+24,*gT=E+32,*itd=E+40,*lf=E+48,*hf=E+56,*sh=E+64,*air=E+72,*sd=E+80,*re=E+88,*aS=TP(12),*ss=aS+16,*rs=aS+24;
    for(I i=0;i<n;i++){bL[(p+i)&mask]=iL[i];bR[(p+i)&mask]=iR[i];eL[i]=eR[i]=0;}
    I ramp=fl_&8;
    if(ramp){run=1;D a=P[20];for(I i=0;i<n;i++){if(run){I dn=1;for(I k=0;k<8;k++){tS[k]+=a*(tT[k]-tS[k]);gn[k]+=a*(gT[k]-gn[k]);if(__builtin_fabs(tT[k]-tS[k])>1e-3||__builtin_fabs(gT[k]-gn[k])>1e-7*(1+__builtin_fabs(gT[k])))dn=0;}
        if(dn){for(I k=0;k<8;k++){tS[k]=tT[k];gn[k]=gT[k];}run=0;}}
      for(I k=0;k<8;k++){TS[k][i]=tS[k];GS[k][i]=gn[k];}}}
    for(I k=0;k<8;k++){D s=sd[k],xl=s<0?itd[k]:0,xr=s>0?itd[k]:0;
      for(I c=0;c<2;c++){D ex=c?xr:xl;const D*b0=c?bR:bL,*b1=c?bL:bR;D*y=c?xR:xL;
        if(ramp)for(I i=0;i<n;i++){D d=TS[k][i]+ex;I di=(I)d;D fr=d-di;I j=p+i-di;y[i]=b0[j&mask]*(1.0-fr)+b0[(j-1)&mask]*fr;if(fl_&4)oa[i]=b1[j&mask]*(1.0-fr)+b1[(j-1)&mask]*fr;}
        else{D d=tS[k]+ex;I di=(I)d;D fr=d-di;rtap(y,b0,mask,p-di,fr,n);if(fl_&4)rtap(oa,b1,mask,p-di,fr,n);}
        if(fl_&4){if(s==0)for(I i=0;i<n;i++)y[i]=0.5*(y[i]+oa[i]);
          else{D own=((s<0)==(c==0))?0.3:0.7,oth=own==0.3?0.7:0.3;for(I i=0;i<n;i++)y[i]=own*y[i]+oth*oa[i];}}}
      V a=sp(air[k]),b=sp(1.0-air[k]),y=ld(aS+2*k),g=sp(gn[k]),w=sp(wg[k]),q=sp(0.85),r=ld(rs+2*k),ar=sp(P[21]),br=sp(1.0-P[21]),c6=sp(0.6);
      V hb=mk(s<0?sh[k]:0,s>0?sh[k]:0),hc=mk(s<0?1.0-sh[k]:1.0,s>0?1.0-sh[k]:1.0),l_=mk(s<0?lf[k]:1,s>0?lf[k]:1),h_=mk(s<0?hf[k]:0,s>0?hf[k]:0),z=mk(s<0?ss[k]:0,s>0?ss[k]:0);   // the ear on the far side goes through the head-shadow filter
      I rear=re[k]>0,pl=fl_&4;
      for(I i=0;i<n;i++){y=add(mul(a,y),mul(b,mk(xL[i],xR[i])));V o=y;
        if(s!=0){z=add(mul(hb,z),mul(hc,o));o=add(mul(l_,z),mul(h_,sub(o,z)));}
        if(rear){if(pl){r=add(mul(ar,r),mul(br,o));o=add(r,mul(c6,sub(o,r)));}o=mul(o,q);}
        if(ramp)g=sp(GS[k][i]);o=mul(mul(mul(o,g),mk(wl[i],wr[i])),w);eL[i]+=wasm_f64x2_extract_lane(o,0);eR[i]+=wasm_f64x2_extract_lane(o,1);}
      st(aS+2*k,y);st(rs+2*k,r);if(s<0)ss[k]=wasm_f64x2_extract_lane(z,0);else if(s>0)ss[k]=wasm_f64x2_extract_lane(z,1);}
  }
  if(!(fl_&2)){for(I i=0;i<n;i++){oL[i]=eL[i];oR[i]=eR[i];}return run;}
  { V lo=ld(S+6),mi=ld(S+8),p0=ld(S+16),p1=ld(S+18),p2=ld(S+20),aL=sp(P[4]),bL=sp(1.0-P[4]),aM=sp(P[5]),bM=sp(1.0-P[5]),aA=sp(P[6]),r0=sp(P[7]),r1=sp(P[8]),r2=sp(P[9]),sm_=sp(P[10]),one=sp(1.0),c0=sp(0.45),c1=sp(0.65),c2=sp(0.60),c8=sp(0.08);
#define FOL(p,x,r) {V u=wasm_f64x2_pmin(one,mul(wasm_f64x2_abs(x),sm_));p=rnd(add(p,mul(sub(u,p),wasm_v128_bitselect(aA,r,wasm_f64x2_gt(u,p)))));}
    for(I i=0;i<n;i++){V x=rnd(mk(iL[i]+eL[i],iR[i]+eR[i]));lo=add(mul(lo,aL),mul(x,bL));mi=add(mul(mi,aM),mul(x,bM));V b1=sub(mi,lo),b2=sub(x,mi);
      FOL(p0,lo,r0)FOL(p1,b1,r1)FOL(p2,b2,r2)
      V s=add(add(mul(mul(lo,sub(one,mul(c0,p0))),c8),mul(b1,sub(one,mul(c1,p1)))),mul(b2,sub(one,mul(c2,p2))));sL[i]=wasm_f64x2_extract_lane(s,0);sR[i]=wasm_f64x2_extract_lane(s,1);}
    st(S+6,lo);st(S+8,mi);st(S+16,p0);st(S+18,p1);st(S+20,p2);}
  F*fb=(F*)t[13];I fh=t[14],fp=t[15];const I*ds=(const I*)t[16];
  { V aX=sp(P[12]),bX=sp(1.0-P[12]),aB=sp(P[13]),bB=sp(1.0-P[13]),gl=sp(P[14]),gh=sp(P[15]),k1=sp(0.15),k2=sp(0.85);
    for(I c=0;c<8;c+=2){D*A=rv[c],*B=rv[c+1];rf(A,fb+c*fh,fh,fp-ds[c],n);rf(B,fb+(c+1)*fh,fh,fp-ds[c+1],n);V xz=ld(S+24+c),az=ld(S+32+c);
      for(I i=0;i<n;i++){V r=mk(A[i],B[i]),lp=add(mul(xz,aX),mul(r,bX)),z=add(mul(az,aB),mul(bB,r));xz=rnd(lp);az=rnd(z);
        V o=add(mul(z,k1),mul(add(mul(gl,lp),mul(gh,sub(r,lp))),k2));A[i]=wasm_f64x2_extract_lane(o,0);B[i]=wasm_f64x2_extract_lane(o,1);}
      st(S+24+c,xz);st(S+32+c,az);}
    for(I i=0;i<n;i+=2){V a=ld(rv[0]+i);for(I c=1;c<8;c++)a=add(a,ld(rv[c]+i));st(sm+i,mul(sp(0.25),a));}
    V a=sp(P[16]),b=sp(1.0-P[16]),fs=sp(P[11]),k=sp(0.68);
    for(I c=0;c<8;c+=2){V z=ld(S+40+c);F*A=fb+c*fh,*B=A+fh;I j=fp;for(I i=0;i<n;i++){V m=sub(mk(rv[c][i],rv[c+1][i]),sp(sm[i])),f=add(mul(z,a),mul(m,b));z=rnd(f);
        V o=wasm_f32x4_demote_f64x2_zero(add(mul(mk(sL[i],sR[i]),fs),mul(f,k)));A[j]=wasm_f32x4_extract_lane(o,0);B[j]=wasm_f32x4_extract_lane(o,1);if(++j==fh)j=0;}
      st(S+40+c,z);}}
  { F*bL=(F*)t[17],*bR=(F*)t[18];I vh=t[19],vp=t[20];const I*vd=(const I*)t[21];const D*vc=TP(22);
    {I j=vp;for(I i=0;i<n;i++){bL[j]=(F)sL[i];bR[j]=(F)sR[i];if(++j==vh)j=0;}}
    for(I i=0;i<n;i++)va_[i]=vb_[i]=vc_[i]=0;
    for(I k=0;k<12;k++){V g=sp(vc[k]),h=sp(vc[12+k]);
      rf(q_,bL,vh,vp-vd[k],n);for(I i=0;i<n;i+=2)st(va_+i,add(ld(va_+i),mul(ld(q_+i),g)));
      rf(q_,bR,vh,vp-vd[k],n);for(I i=0;i<n;i+=2)st(vb_+i,add(ld(vb_+i),mul(ld(q_+i),g)));
      rf(q_,bR,vh,vp-vd[12+k],n);for(I i=0;i<n;i+=2)st(vc_+i,add(ld(vc_+i),mul(ld(q_+i),h)));}
    D a=P[17],b=1.0-a,a2=P[18],b2=1.0-a2,dc=P[19];V u=ld(S+10),v=ld(S+12);D w0=S[14],w1=S[15];
    for(I i=0;i<n;i++){u=add(mul(u,sp(a)),mul(mk(va_[i],vb_[i]),sp(b)));v=add(mul(v,sp(a2)),mul(u,sp(b2)));w0=w0*a+vc_[i]*b;w1=w1*a2+w0*b2;
      D l=(rv[0][i]+rv[2][i]+rv[4][i]+rv[6][i])*0.175,r=(rv[1][i]+rv[3][i]+rv[5][i]+rv[7][i])*0.175;
      l+=wasm_f64x2_extract_lane(v,0)*0.16;r+=((1.0-dc)*wasm_f64x2_extract_lane(v,1)+dc*w1)*0.16;
      oL[i]=(D)(F)(l*lg[i])+eL[i];oR[i]=(D)(F)(r*lg[i])+eR[i];}
    st(S+10,u);st(S+12,v);S[14]=w0;S[15]=w1;}
  return run;
}
// n outputs of a K-tap filter; x points at the newest sample of the first output, the older ones lie before it. Four at a time
X void fir(const D*R h,I K,const D*R x,D*R y,I n){I i=0;
  for(;i+4<=n;i+=4){V a=sp(0.0),b=a;const D*q=x+i;for(I k=0;k<K;k++){V c=wasm_v128_load64_splat(h+k);a=add(a,mul(c,ld(q-k)));b=add(b,mul(c,ld(q-k+2)));}st(y+i,a);st(y+i+2,b);}
  for(;i<n;i++){D s=0;for(I k=0;k<K;k++)s+=h[k]*x[i-k];y[i]=s;}
}
// BauerV3: c = w0..w3, ap, lp b0 b1 b2 a1 a2, hs b0 b1 a1, cp b0 b1 b2 a1 a2, head, centre, feed target, feed step; s = the three rows of 8; f = {feed now, steps left}
X void bauer(const D*c,D*s,D*f,D*bl,D*br,D*by,I mask,I p,I di,const D*xl,const D*xr,D*ol,D*or_,I n){
  D now=f[0];I left=(I)f[1];D hd=c[18],ce=c[19],g0=1.0-hd,gc=1.0-ce;
  D x3[3],y4[3],z0[3],z1[3],z2[3];for(I r=0;r<3;r++){z0[r]=s[8*r];z1[r]=s[8*r+1];z2[r]=s[8*r+2];x3[r]=s[8*r+3];y4[r]=s[8*r+4];}
  V m5=mk(s[5],s[13]),m6=mk(s[6],s[14]);V xz=mk(x3[0],x3[1]),yz=mk(y4[0],y4[1]),a0=mk(z0[0],z0[1]),a1=mk(z1[0],z1[1]),a2=mk(z2[0],z2[1]);
  for(I i=0;i<n;i++,p=(p+1)&mask){
    if(left>0){now+=c[21];if(--left==0)now=c[20];}
    bl[p]=xl[i];br[p]=xr[i];I j0=(p-di+1)&mask,j1=(p-di)&mask,j2=(p-di-1)&mask,j3=(p-di-2)&mask;V in=mk(xl[i],xr[i]);
    V x=add(add(add(mul(sp(c[0]),mk(bl[j0],br[j0])),mul(sp(c[1]),mk(bl[j1],br[j1]))),mul(sp(c[2]),mk(bl[j2],br[j2]))),mul(sp(c[3]),mk(bl[j3],br[j3])));
    V y=sub(add(mul(sp(c[4]),x),xz),mul(sp(c[4]),yz));xz=x;yz=y;
    V l=add(mul(sp(c[5]),y),a0);a0=add(sub(mul(sp(c[6]),y),mul(sp(c[8]),l)),a1);a1=sub(mul(sp(c[7]),y),mul(sp(c[9]),l));
    V h=add(mul(sp(c[10]),y),a2);a2=sub(mul(sp(c[11]),y),mul(sp(c[12]),h));
    V cr=mul(sp(now),add(mul(sp(g0),l),mul(sp(hd),h)));                      // (left, right) after the head
    V m=add(in,wasm_i64x2_shuffle(cr,cr,1,0)),o=add(mul(sp(c[13]),m),m5);m5=add(sub(mul(sp(c[14]),m),mul(sp(c[16]),o)),m6);m6=sub(mul(sp(c[15]),m),mul(sp(c[17]),o));
    D mid=0.5*(xl[i]+xr[i]),u=0.5*(xl[i]-xr[i])-0.5*(wasm_f64x2_extract_lane(cr,0)-wasm_f64x2_extract_lane(cr,1));
    D X_=c[0]*by[j0]+c[1]*by[j1]+c[2]*by[j2]+c[3]*by[j3],Y=c[4]*X_+x3[2]-c[4]*y4[2];x3[2]=X_;y4[2]=Y;
    D L=c[5]*Y+z0[2];z0[2]=c[6]*Y-c[8]*L+z1[2];z1[2]=c[7]*Y-c[9]*L;D H=c[10]*Y+z2[2];z2[2]=c[11]*Y-c[12]*H;
    D sd=u-now*(g0*L+hd*H);by[p]=sd;
    ol[i]=gc*wasm_f64x2_extract_lane(o,0)+ce*(mid+sd);or_[i]=gc*wasm_f64x2_extract_lane(o,1)+ce*(mid-sd);}
  for(I r=0;r<2;r++){z0[r]=((D*)&a0)[r];z1[r]=((D*)&a1)[r];z2[r]=((D*)&a2)[r];x3[r]=((D*)&xz)[r];y4[r]=((D*)&yz)[r];s[8*r+5]=((D*)&m5)[r];s[8*r+6]=((D*)&m6)[r];}
  for(I r=0;r<3;r++){s[8*r]=z0[r];s[8*r+1]=z1[r];s[8*r+2]=z2[r];s[8*r+3]=x3[r];s[8*r+4]=y4[r];}
  f[0]=now;f[1]=left;
}

// ---- FIELD / HI-END: send control, direct sound, 8-line late field, its coherence filter, output EQ, correlation floor
__attribute__((import_module("env"),import_name("p10"))) extern D p10(D);      // Math.pow(10, x) and Math.hypot: the browser's own, so the numbers are the same
__attribute__((import_module("env"),import_name("hyp"))) extern D hyp(D,D);
#define x0_(v) wasm_f64x2_extract_lane(v,0)
#define x1_(v) wasm_f64x2_extract_lane(v,1)
static inline D c01(D v){return v<0?0:v>1?1:v;}
#define BQ(c,z,q,x) V q=add(mul(sp((c)[0]),x),z##1);z##1=add(sub(mul(sp((c)[1]),x),mul(sp((c)[3]),q)),z##2);z##2=sub(mul(sp((c)[2]),x),mul(sp((c)[4]),q));
X I fsend(const D*P,D*S,const I*lag,I ml,I rp,const D*xl,const D*xr,D*ol,D*or_,I n){
  const D*hp=P,*b0=P+5,*b1=P+10;D aSt=P[15],aG=P[16],aF=P[19],aS=P[20],aA=P[21],aR=P[22],ad=P[23],cl=P[24],k1=0;I hk=0;
  V h1=ld(S),h2=ld(S+2),p1=ld(S+4),p2=ld(S+6),q1=ld(S+8),q2=ld(S+10),lo=ld(S+12),mi=ld(S+14),a1=sp(P[17]),a2=sp(P[18]);D*eF=S+16,*eS=S+19,*gB=S+22,*cL=S+25;D pL=S[30],pR=S[31],uD=S[32],gR=S[33];D*rL=S+34,*rR=S+66;
  for(I i=0;i<n;i++){V in=mk(xl[i],xr[i]);BQ(hp,h,x,in)D gD=1.0;
    if(ad>1e-6){BQ(b0,p,u,in)BQ(b1,q,f,u)
      if((i&3)==0){rL[rp]=x0_(f);rR[rp]=x1_(f);I cp=rp-ml;D fl_=rL[cp&31],fr=rR[cp&31];
        if(fl_*fl_+fr*fr>1e-6){pL+=aSt*(fl_*fl_-pL);pR+=aSt*(fr*fr-pR);D mx=0;for(I k=0;k<5;k++){D v=fl_*rR[(cp-lag[k])&31];cL[k]+=aSt*(v-cL[k]);D av=__builtin_fabs(cL[k]);if(av>mx)mx=av;}
          uD=c01(1-hyp(pL-pR,2*mx)/(pL+pR+1e-18));}
        rp=(rp+1)&31;D ex=c01((uD-0.25)/0.55);gR+=aG*(p10((-6.0*ad*ex)/20)-gR);}
      gD=gR;}
    if(cl<=1e-6){ol[i]=x0_(x)*gD;or_[i]=x1_(x)*gD;}
    else{lo=add(lo,mul(a1,sub(x,lo)));mi=add(mi,mul(a2,sub(x,mi)));V b[3]={lo,sub(mi,lo),sub(x,mi)};
      for(I k=0;k<3;k++){V e=mul(b[k],b[k]);D pw=0.5*(x0_(e)+x1_(e));eF[k]+=aF*(pw-eF[k]);eS[k]+=aS*(pw-eS[k]);D tr=c01((eF[k]/(eS[k]+1e-12)-2.0)/3.0),tg;
        if(tr==0)tg=1.0;else if(tr==1){if(!hk){hk=1;k1=p10((-3.0*cl*1.0)/20);}tg=k1;}else tg=p10((-3.0*cl*tr)/20);
        gB[k]+=(tg<gB[k]?aA:aR)*(tg-gB[k]);}
      V o=mul(add(add(mul(b[0],sp(gB[0])),mul(b[1],sp(gB[1]))),mul(b[2],sp(gB[2]))),sp(gD));ol[i]=x0_(o);or_[i]=x1_(o);}}
  st(S,h1);st(S+2,h2);st(S+4,p1);st(S+6,p2);st(S+8,q1);st(S+10,q2);st(S+12,lo);st(S+14,mi);S[30]=pL;S[31]=pR;S[32]=uD;S[33]=gR;return rp;
}
// FieldDirect: c = w0..w3, ap, hs 3, lp 5 (b0 b1 b2 a1 a2), feed target, feed speed; s = three rows of 6; f = feed now
X void fdirect(const D*c,D*s,D*f,D*bl,D*br,D*by,I mask,I p,I di,const D*xl,const D*xr,D*ol,D*or_,I n){D fe=f[0],s0[5];for(I k=0;k<5;k++)s0[k]=s[12+k];V z[5];for(I k=0;k<5;k++)z[k]=mk(s[k],s[6+k]);
  for(I i=0;i<n;i++,p=(p+1)&mask){fe+=(c[13]-fe)*c[14];bl[p]=xl[i];br[p]=xr[i];I j0=(p-di+1)&mask,j1=(p-di)&mask,j2=(p-di-1)&mask,j3=(p-di-2)&mask;
    V x=add(add(add(mul(sp(c[0]),mk(bl[j0],br[j0])),mul(sp(c[1]),mk(bl[j1],br[j1]))),mul(sp(c[2]),mk(bl[j2],br[j2]))),mul(sp(c[3]),mk(bl[j3],br[j3])));
    V y=sub(add(mul(sp(c[4]),x),z[0]),mul(sp(c[4]),z[1]));z[0]=x;z[1]=y;V y2=add(mul(sp(c[5]),y),z[2]);z[2]=sub(mul(sp(c[6]),y),mul(sp(c[7]),y2));
    V y3=add(mul(sp(c[8]),y2),z[3]);z[3]=add(sub(mul(sp(c[9]),y2),mul(sp(c[11]),y3)),z[4]);z[4]=sub(mul(sp(c[10]),y2),mul(sp(c[12]),y3));V cr=mul(sp(fe),y3);
    D mid=0.5*(xl[i]+xr[i]),u=0.5*(xl[i]-xr[i])-0.5*(x0_(cr)-x1_(cr));
    D X_=c[0]*by[j0]+c[1]*by[j1]+c[2]*by[j2]+c[3]*by[j3],Y=c[4]*X_+s0[0]-c[4]*s0[1];s0[0]=X_;s0[1]=Y;D Y2=c[5]*Y+s0[2];s0[2]=c[6]*Y-c[7]*Y2;D Y3=c[8]*Y2+s0[3];s0[3]=c[9]*Y2-c[11]*Y3+s0[4];s0[4]=c[10]*Y2-c[12]*Y3;
    D sd=u-fe*Y3;by[p]=sd;ol[i]=mid+sd;or_[i]=mid-sd;}
  for(I k=0;k<5;k++){s[k]=x0_(z[k]);s[6+k]=x1_(z[k]);s[12+k]=s0[k];}f[0]=fe;
}
static inline void had8(D*w){V a=ld(w),b=ld(w+2),c=ld(w+4),d=ld(w+6);
#define H1(v) v=add(wasm_i64x2_shuffle(v,v,0,0),mul(wasm_i64x2_shuffle(v,v,1,1),mk(1.0,-1.0)));
  H1(a)H1(b)H1(c)H1(d) V e=add(a,b),f=sub(a,b),g=add(c,d),h=sub(c,d);st(w,add(e,g));st(w+2,add(f,h));st(w+4,sub(e,g));st(w+6,sub(f,h));}
// the VFM of 8 lines for one sample; q = {mix, on, step}
static void vfm8(const D*y,D*mx,D*v1,D*v2,const I*d1,const I*d2,I L,I i,D*q){I M=L-1;D w[8] __attribute__((aligned(16)));const D nf=0.35355339059327373;
  for(I j=0;j<8;j++)w[j]=y[j]*nf;had8(w);
  for(I j=0;j<8;j++){v1[j*L+(i&M)]=w[j];w[j]=v1[j*L+((i-d1[j])&M)]*nf;}had8(w);
  for(I j=0;j<8;j++){v2[j*L+(i&M)]=w[j];w[j]=v2[j*L+((i-d2[j])&M)]*nf;}had8(w);
  D m=q[0],t=q[1];if(m!=t){if(t>m){m+=q[2];if(m>1)m=1;}else{m-=q[2];if(m<0)m=0;}q[0]=m;}
  if(m==1)for(I j=0;j<8;j++)mx[j]=w[j];else for(I j=0;j<8;j++)mx[j]=m*w[j]+(1-m)*mx[j];
  if(m==0)for(I j=0;j<8*L;j++)v1[j]=v2[j]=0;
}
// FieldFdn8. Returns the VFM's sample count
X I ffdn(const I*t,const D*P,D idx,I lc,I n){
  static D XL[N_+2],XR[N_+2],SM[N_+2],Y8[8][N_+2],OA[N_+2],OB[N_+2];const D*xl=TP(0),*xr=TP(1);D*ol=TP(2),*or_=TP(3),*buf=TP(4);I L=t[5],mask=L-1;D*pb[2]={TP(6),TP(7)};I pm=t[8],pre=t[9],id=(I)(long long)idx;
  D*ab=TP(10);const I*aD=(const I*)t[11];I*aP=(I*)t[12];I as=t[13];const D*dl=TP(14);D*cu=TP(15),*se=cu+8;const D*tg=TP(16),*G=TP(17);D*lp=TP(18),*ob=TP(19);I vi=t[25];D*q=TP(26);
  for(I i=0;i<n;i++){pb[0][(id+i)&pm]=xl[i];pb[1][(id+i)&pm]=xr[i];}
  for(I c=0;c<2;c++){D*x=c?XR:XL;for(I i=0;i<n;i++)x[i]=pb[c][(id+i-pre)&pm];for(I k=0;k<4;k++){I e=4*c+k,D_=aD[e],p=aP[e];D*b=ab+e*as;for(I i=0;i<n;i++){D wd=b[p],w=x[i]+0.55*wd;b[p]=w;x[i]=-0.55*w+wd;if(++p>=D_)p=0;}aP[e]=p;}}
  V a1=sp(P[0]),a2=sp(P[1]);
  for(I c=0;c<8;c+=2){V cc=ld(cu+c),ss=ld(se+c),d=ld(dl+c),l1=ld(lp+c),l2=ld(lp+8+c),g0=ld(G+c),g1=ld(G+8+c),g2=ld(G+16+c),one=sp(1.0);const D*A=buf+c*L,*B=A+L;D*ya=Y8[c],*yb=Y8[c+1];const D*tt=tg+c;
    for(I i=0;i<n;i++){if(((lc+i)&15)==0){ss=mul(sub(ld(tt),cc),sp(0.0625));tt+=8;}cc=add(cc,ss);
      V rd=sub(sp(idx+i),add(d,cc)),f=wasm_f64x2_floor(rd),fr=sub(rd,f);I i0=(I)(long long)x0_(f),i1=(I)(long long)x1_(f);
      V v=add(mul(mk(A[i0&mask],B[i1&mask]),sub(one,fr)),mul(mk(A[(i0+1)&mask],B[(i1+1)&mask]),fr));
      l1=add(l1,mul(a1,sub(v,l1)));l2=add(l2,mul(a2,sub(v,l2)));V y=add(add(mul(g0,l1),mul(g1,sub(l2,l1))),mul(g2,sub(v,l2)));ya[i]=x0_(y);yb[i]=x1_(y);}
    st(cu+c,cc);st(se+c,ss);st(lp+c,l1);st(lp+8+c,l2);}
  const D*iL=G+24,*iR=G+32,*uL=G+40,*uR=G+48;
  for(I i=0;i<n;i+=2){V s=ld(Y8[0]+i),a=mul(sp(uL[0]),s),b=mul(sp(uR[0]),s);for(I c=1;c<8;c++){V y=ld(Y8[c]+i);s=add(s,y);a=add(a,mul(sp(uL[c]),y));b=add(b,mul(sp(uR[c]),y));}st(SM+i,mul(sp(0.25),s));st(OA+i,a);st(OB+i,b);}
  if(q[1]!=0||q[0]>0){for(I i=0;i<n;i++){D y[8] __attribute__((aligned(16))),m[8];for(I j=0;j<8;j++){y[j]=Y8[j][i];m[j]=y[j]-SM[i];}
      if(q[1]!=0||q[0]>0){vfm8(y,m,TP(20),TP(21),(const I*)t[22],(const I*)t[23],t[24],vi,q);vi++;}
      for(I j=0;j<8;j++)buf[j*L+((id+i)&mask)]=m[j]+iL[j]*XL[i]+iR[j]*XR[i];}}
  else for(I j=0;j<8;j++){D*b=buf+j*L;for(I i=0;i<n;i++)b[(id+i)&mask]=(Y8[j][i]-SM[i])+iL[j]*XL[i]+iR[j]*XR[i];}
  V o1=ld(ob),o2=ld(ob+2),b0=sp(P[2]),b1=sp(P[3]),b2=sp(P[4]);
  for(I i=0;i<n;i++){V o=mk(OA[i],OB[i]);o1=add(o1,mul(a1,sub(o,o1)));o2=add(o2,mul(a2,sub(o,o2)));V y=add(add(mul(b0,o1),mul(b1,sub(o2,o1))),mul(b2,sub(o,o2)));ol[i]=x0_(y);or_[i]=x1_(y);}
  st(ob,o1);st(ob+2,o2);return vi;
}
// radix-2 FFT of 256 (the same steps as rmFft); tw: for each length 4 .. 256 half cosines, then half sines
static void f256(D*R re,D*R im,const I*rev,const D*tw,D sg){
  for(I i=0;i<256;i++){I j=rev[i];if(i<j){D t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t;}}
  for(I i=0;i<256;i+=2){D ar=re[i],ai=im[i],br=re[i+1],bi=im[i+1];re[i]=ar+br;im[i]=ai+bi;re[i+1]=ar-br;im[i+1]=ai-bi;}
  V s=sp(sg);for(I h=2;h<256;h<<=1){const D*c=tw,*d=tw+h;tw+=2*h;
    for(I a=0;a<256;a+=2*h){D*R r0=re+a,*R r1=r0+h,*R i0=im+a,*R i1=i0+h;for(I k=0;k<h;k+=2){V wr=ld(c+k),wi=mul(s,ld(d+k)),x=ld(r1+k),y=ld(i1+k),tr=sub(mul(x,wr),mul(y,wi)),ti=add(mul(x,wi),mul(y,wr)),p=ld(r0+k),q=ld(i0+k);st(r1+k,sub(p,tr));st(i1+k,sub(q,ti));st(r0+k,add(p,tr));st(i0+k,add(q,ti));}}}
}
// PackedCohConv.run on 128 samples of l / r (in place); pv = the last mid / side block, H and fdl: P x 4 x 256
X void fcoh(D*l,D*r,D*pv,const D*H,D*fdl,I fp,I P,const I*rev,const D*tw){static D re[256] __attribute__((aligned(16))),im[256] __attribute__((aligned(16)));
  for(I j=0;j<128;j++){D m=0.5*(l[j]+r[j]),s=0.5*(l[j]-r[j]);re[j]=pv[j];im[j]=pv[128+j];re[128+j]=pv[j]=m;im[128+j]=pv[128+j]=s;}
  f256(re,im,rev,tw,1.0);D*x=fdl+fp*1024;
  for(I k=0;k<256;k++){I j=(256-k)&255;x[k]=0.5*(re[k]+re[j]);x[256+k]=0.5*(im[k]-im[j]);x[512+k]=0.5*(im[k]+im[j]);x[768+k]=-0.5*(re[k]-re[j]);}
  for(I k=0;k<256;k++)re[k]=im[k]=0;
  for(I p=0;p<P;p++){const D*y=fdl+((fp-p+P)%P)*1024,*h=H+p*1024;for(I k=0;k<256;k+=2){V mr=ld(y+k),mi=ld(y+256+k),sr=ld(y+512+k),si=ld(y+768+k),a=ld(h+k),b=ld(h+256+k),c=ld(h+512+k),d=ld(h+768+k);
      V ar=sub(mul(a,mr),mul(b,mi)),ai=add(mul(a,mi),mul(b,mr)),br=sub(mul(c,sr),mul(d,si)),bi=add(mul(c,si),mul(d,sr));st(re+k,add(ld(re+k),sub(ar,bi)));st(im+k,add(ld(im+k),add(ai,br)));}}
  f256(re,im,rev,tw,-1.0);for(I j=0;j<128;j++){D m=re[128+j]*(1.0/256),s=im[128+j]*(1.0/256);l[j]=m+s;r[j]=m-s;}
}
// EQ sections (rows of 6, the 4th unused) on both channels side by side; tiny states are cleared after each block
X void eq2(const D*c,I rows,D*z,D*l,D*r,I n){static V a[1024];for(I i=0;i<n;i++)a[i]=mk(l[i],r[i]);I k=0;
#define E_L(j) const D*c##j=c+6*(k+j);V p##j##0=sp(c##j[0]),p##j##1=sp(c##j[1]),p##j##2=sp(c##j[2]),p##j##4=sp(c##j[4]),p##j##5=sp(c##j[5]),y##j=ld(z+4*(k+j)),w##j=ld(z+4*(k+j)+2);
#define E_R(j) {V o=add(mul(p##j##0,v),y##j);y##j=add(sub(mul(p##j##1,v),mul(p##j##4,o)),w##j);w##j=sub(mul(p##j##2,v),mul(p##j##5,o));v=o;}
#define E_Z(v) wasm_v128_andnot(v,wasm_f64x2_lt(wasm_f64x2_abs(v),sp(1e-25)))
#define E_S(j) st(z+4*(k+j),E_Z(y##j));st(z+4*(k+j)+2,E_Z(w##j));
  for(;k+4<=rows;k+=4){E_L(0)E_L(1)E_L(2)E_L(3)for(I i=0;i<n;i++){V v=a[i];E_R(0)E_R(1)E_R(2)E_R(3)a[i]=v;}E_S(0)E_S(1)E_S(2)E_S(3)}
  for(;k+2<=rows;k+=2){E_L(0)E_L(1)for(I i=0;i<n;i++){V v=a[i];E_R(0)E_R(1)a[i]=v;}E_S(0)E_S(1)}
  for(;k<rows;k++){E_L(0)for(I i=0;i<n;i++){V v=a[i];E_R(0)a[i]=v;}E_S(0)}
  for(I i=0;i<n;i++){l[i]=x0_(a[i]);r[i]=x1_(a[i]);}
}
// one band-pass section on both channels (l, r -> bl, br) and the sums l*l, r*r, l*r of the result
X void bpe(const D*c,D*z,const D*l,const D*r,D*bl,D*br,D*e,I n){V a=ld(z),b=ld(z+2),s=sp(0.0);D x=0;V p0=sp(c[0]),p1=sp(c[1]),p2=sp(c[2]),p4=sp(c[4]),p5=sp(c[5]);
  for(I i=0;i<n;i++){V v=mk(l[i],r[i]),o=add(mul(p0,v),a);a=add(sub(mul(p1,v),mul(p4,o)),b);b=sub(mul(p2,v),mul(p5,o));bl[i]=x0_(o);br[i]=x1_(o);s=add(s,mul(o,o));x+=x0_(o)*x1_(o);}
  st(z,a);st(z+2,b);e[0]=x0_(s);e[1]=x1_(s);e[2]=x;}

// ---- Pro 11 v4 and Pro 21: high-pass, reflections, the 8-line reverb (Fdn)
// one section (b0 b1 b2 a1 a2) on both channels; z = z1 L R, z2 L R
X void hp2(const D*c,D*z,const D*xl,const D*xr,D*ol,D*or_,I n){V p1=ld(z),p2=ld(z+2);for(I i=0;i<n;i++){V in=mk(xl[i],xr[i]);BQ(c,p,o,in)ol[i]=x0_(o);or_[i]=x1_(o);}st(z,p1);st(z+2,p2);}
// TapSet: T = m rows of 11: delay L (whole, fraction), delay R, one-pole L R, gain L R, early?, states L R
X void taps(const D*hl,const D*hr,I mask,I wp,D*T,I m,D*eL,D*eR,D*lL,D*lR,I n){static D a[N_+2],b[N_+2];for(I i=0;i<n;i++)eL[i]=eR[i]=lL[i]=lR[i]=0;
  for(I k=0;k<m;k++,T+=11){rtap(a,hl,mask,wp-(I)T[0],T[1],n);rtap(b,hr,mask,wp-(I)T[2],T[3],n);
    if(T[4]>0){D q=1.0-T[4],z=T[9];for(I i=0;i<n;i++)a[i]=z=q*a[i]+T[4]*z;T[9]=z;}
    if(T[5]>0){D q=1.0-T[5],z=T[10];for(I i=0;i<n;i++)b[i]=z=q*b[i]+T[5]*z;T[10]=z;}
    D*y=T[8]!=0?eL:lL,*w=T[8]!=0?eR:lR;V g=sp(T[6]),h=sp(T[7]);for(I i=0;i<n;i+=2){st(y+i,add(ld(y+i),mul(ld(a+i),g)));st(w+i,add(ld(w+i),mul(ld(b+i),h)));}}
}
// VertTaps: T = m rows of 6 (delay L, R, gain, sections), c = the sections (5 each), z = their states (4 each) one after another
X void vtaps(const D*hl,const D*hr,I mask,I wp,const D*T,I m,const D*c,D*z,D*oL,D*oR,I n){static D a[N_+2],b[N_+2];for(I i=0;i<n;i++)oL[i]=oR[i]=0;
  for(I k=0;k<m;k++,T+=6){rtap(a,hl,mask,wp-(I)T[0],T[1],n);rtap(b,hr,mask,wp-(I)T[2],T[3],n);
    for(I s=(I)T[5];s>0;s--,c+=5,z+=4){V p1=ld(z),p2=ld(z+2);for(I i=0;i<n;i++){V in=mk(a[i],b[i]);BQ(c,p,o,in)a[i]=x0_(o);b[i]=x1_(o);}st(z,p1);st(z+2,p2);}
    for(I i=0;i<n;i++){oL[i]+=T[4]*a[i];oR[i]+=T[4]*b[i];}}
}
// Fdn.step for n samples. dl: 8 delays, ad / ap: the 8 all-pass delays and positions (left four, right four), G: gLo 8, gHi 8, xo, co, aLo, aHi, kLo, kHi; z: 8 line states, then mid / side
X void fdn8(const D*xl,const D*xr,D*ol,D*or_,D*buf,I size,I ptr,const I*dl,D*ab,I as,const I*ad,I*ap_,const D*G,D*z,I n){
  static D X2[2][N_+2],d[8][N_+2],f[8][N_+2],h[N_+2];
  for(I c=0;c<2;c++){D*x=X2[c];const D*s=c?xr:xl;for(I i=0;i<n;i++)x[i]=s[i];for(I k=0;k<4;k++){I e=4*c+k,D_=ad[e],p=ap_[e];D*b=ab+e*as;for(I i=0;i<n;i++){D o=b[p],w=x[i]+0.55*o;b[p]=w;x[i]=-0.55*w+o;if(++p==D_)p=0;}ap_[e]=p;}}
  D xo=G[16];V q=sp(1.0-xo),r=sp(xo);
  for(I c=0;c<8;c+=2){const D*A=buf+c*size,*B=A+size;I p=ptr-dl[c],s=ptr-dl[c+1];if(p<0)p+=size;if(s<0)s+=size;V zz=ld(z+c),lo=ld(G+c),hi=ld(G+8+c);
    for(I i=0;i<n;i++){V v=mk(A[p],B[s]);if(++p==size)p=0;if(++s==size)s=0;zz=add(mul(q,v),mul(r,zz));V y=add(mul(lo,zz),mul(hi,sub(v,zz)));d[c][i]=x0_(v);d[c+1][i]=x1_(v);f[c][i]=x0_(y);f[c+1][i]=x1_(y);}st(z+c,zz);}
  for(I i=0;i<n;i+=2){V s=ld(f[0]+i);for(I c=1;c<8;c++)s=add(s,ld(f[c]+i));st(h+i,mul(sp(0.25),s));}
  for(I c=0;c<8;c++){D*b=buf+c*size;const D*x=X2[c>>2];I p=ptr;for(I i=0;i<n;i++){b[p]=x[i]+f[c][i]-h[i];if(++p==size)p=0;}}
  D co=G[17],c1=1.0-co,aL=G[18],aH=G[19],kL=G[20],kH=G[21],zm=z[8],zs=z[9];
  for(I i=0;i<n;i++){D m=0.5*(d[0][i]+d[2][i]+d[4][i]+d[6][i]),s=0.5*(d[1][i]+d[3][i]+d[5][i]+d[7][i]);zm=c1*m+co*zm;zs=c1*s+co*zs;D mh=m-zm,sh=s-zs;ol[i]=kL*(zm+aL*zs)+kH*(mh+aH*sh);or_[i]=kL*(zm-aL*zs)+kH*(mh-aH*sh);}
  z[8]=zm;z[9]=zs;
}
// Pro 21: the four bands of both feeds into the rings (each ring: four runs of `hist`)
X void p21in(const D*c,D*z,const D*xl,const D*xr,D*r0,D*r1,I hist,I ptr,I n){I mask=hist-1;V a1=ld(z),a2=ld(z+2),b1=ld(z+4),b2=ld(z+6),d1=ld(z+8),d2=ld(z+10);
  for(I i=0;i<n;i++){V x=mk(xl[i],xr[i]);BQ(c,a,u,x)BQ(c+5,b,v,x)BQ(c+10,d,w,x)V g=sub(v,u),h=sub(w,v),j=sub(x,w);I p=(ptr+i)&mask;
    r0[p]=x0_(u);r1[p]=x1_(u);r0[hist+p]=x0_(g);r1[hist+p]=x1_(g);r0[2*hist+p]=x0_(h);r1[2*hist+p]=x1_(h);r0[3*hist+p]=x0_(j);r1[3*hist+p]=x1_(j);}
  st(z,a1);st(z+2,a2);st(z+4,b1);st(z+6,b2);st(z+8,d1);st(z+10,d2);}
// the band sum of one reflection at one ear; g = the band gains now (4) and at the end of the block (4)
static void p21y(const D*r,I hist,I ptr,const D*g,D d0,D d1,D*Y,I n){static D A_[4100];D*A=A_+2;I mask=hist-1;
  if(d0==d1&&g[0]==g[4]&&g[1]==g[5]&&g[2]==g[6]&&g[3]==g[7]){D d=d0<1.0?1.0:d0;I di=(I)d;D fr=d-di;V b0=sp(g[0]),b1=sp(g[1]),b2=sp(g[2]),b3=sp(g[3]);I q=(ptr-1-di)&mask;
    if(q+n+2<=hist){const D*s=r+q;for(I i=0;i<=n;i+=2)st(A-1+i,add(add(add(mul(b0,ld(s+i)),mul(b1,ld(s+hist+i))),mul(b2,ld(s+2*hist+i))),mul(b3,ld(s+3*hist+i))));}
    else for(I i=0;i<=n;i++){I p=(q+i)&mask;A[i-1]=g[0]*r[p]+g[1]*r[hist+p]+g[2]*r[2*hist+p]+g[3]*r[3*hist+p];}
    V w=sp(1.0-fr),f=sp(fr);for(I i=0;i<n;i+=2)st(Y+i,add(mul(w,ld(A+i)),mul(f,ld(A+i-1))));}
  else{D dd=d1-d0,e0=g[4]-g[0],e1=g[5]-g[1],e2=g[6]-g[2],e3=g[7]-g[3];for(I k=0;k<n;k++){D fb=(k+1)/(D)n,d=d0+dd*fb;if(d<1.0)d=1.0;I di=(I)d;D fr=d-di,w0=1.0-fr;I i0=(ptr+k-di)&mask,i1=(ptr+k-di-1)&mask;
      Y[k]=(g[0]+e0*fb)*(r[i0]*w0+r[i1]*fr)+(g[1]+e1*fb)*(r[hist+i0]*w0+r[hist+i1]*fr)+(g[2]+e2*fb)*(r[2*hist+i0]*w0+r[2*hist+i1]*fr)+(g[3]+e3*fb)*(r[3*hist+i0]*w0+r[3*hist+i1]*fr);}}
}
// all reflections, added to oL / oR. T = m rows of 20: gains now 4, gains to 4, delays now L R, to L R, far ear, a, lf, hf, head-shadow states L R, loudspeaker, -
// four at a time, so that the four head-shadow filters run side by side
X void p21ev(const D*r0,const D*r1,I hist,I ptr,D*T,I m,D head,D*oL,D*oR,I n){static D Y[8][4100];
  for(I e=0;e<m;e+=4){I c=m-e<4?m-e:4;D*z[4],*s[4],a[4],lf[4],hf[4];
    for(I j=0;j<c;j++){D*t=T+20*(e+j);const D*r=t[18]!=0?r1:r0;for(I q=0;q<2;q++)p21y(r,hist,ptr,t,t[8+q],t[10+q],Y[2*j+q],n);I f=(I)t[12];z[j]=Y[2*j+f];s[j]=t+16+f;a[j]=t[13];lf[j]=t[14];hf[j]=t[15];}
    if(head>0){for(I j=c;j<4;j++){static D no;z[j]=z[0];s[j]=&no;a[j]=0;lf[j]=hf[j]=0;}      // (missing ones: computed, not used)
      V a0=mk(a[0],a[1]),a1=mk(a[2],a[3]),one=sp(1.0),i0=sub(one,a0),i1=sub(one,a1),l0=mk(lf[0],lf[1]),l1=mk(lf[2],lf[3]),h0=mk(hf[0],hf[1]),h1=mk(hf[2],hf[3]),s0=mk(*s[0],*s[1]),s1=mk(*s[2],*s[3]),hd=sp(head);
      for(I k=0;k<n;k++){V y=mk(z[0][k],z[1][k]),w=mk(z[2][k],z[3][k]);s0=add(mul(a0,s0),mul(i0,y));s1=add(mul(a1,s1),mul(i1,w));
        y=add(y,mul(hd,sub(add(mul(l0,s0),mul(h0,sub(y,s0))),y)));w=add(w,mul(hd,sub(add(mul(l1,s1),mul(h1,sub(w,s1))),w)));
        if(c>3)z[3][k]=x1_(w);if(c>2)z[2][k]=x0_(w);if(c>1)z[1][k]=x1_(y);z[0][k]=x0_(y);}
      *s[0]=x0_(s0);*s[1]=x1_(s0);*s[2]=x0_(s1);*s[3]=x1_(s1);}
    for(I j=0;j<c;j++){const D*a_=Y[2*j],*b_=Y[2*j+1];for(I k=0;k<n;k+=2){st(oL+k,add(ld(oL+k),ld(a_+k)));st(oR+k,add(ld(oR+k),ld(b_+k)));}}}
}

// ---- COUPLED and Pro 23: early reflections with the head's shadow, all-pass chains, a gliding feedback network, three-band coherence
// n values of a ring from i0 on: a pointer into the ring, or a copy where they wrap round
static inline const D*rp(const D*b,I mask,I i0,D*tmp,I n){i0&=mask;if(i0+n<=mask+1)return b+i0;for(I i=0;i<n;i++)tmp[i]=b[(i0+i)&mask];return tmp;}
static inline void wr2(D*b,I mask,I i0,const D*x,I n){for(I i=0;i<n;i++)b[(i0+i)&mask]=x[i];}
// T = K rows of 8: delay near, far, gain near, far, shadow a, lf, hf, side (> 0: right); sh: K states
static void ertaps(const D*bL,const D*bR,I mask,I id,const D*T,D*sh,I K,D*eL,D*eR,I n){D ta[N_],tb[N_];for(I i=0;i<n;i++)eL[i]=eR[i]=0;
  for(I k=0;k<K;k++,T+=8){I rt=T[7]>0;const D*b=rt?bR:bL,*p=rp(b,mask,id-(I)T[0],ta,n),*f=rp(b,mask,id-(I)T[1],tb,n);D*N=rt?eR:eL,*F_=rt?eL:eR,g=T[2],h=T[3],a=T[4],a1=1-a,l=T[5],u=T[6],s=sh[k];
    for(I i=0;i<n;i++)N[i]+=p[i]*g;for(I i=0;i<n;i++){D x=f[i];s=a*s+a1*x;F_[i]+=(l*s+u*(x-s))*h;}sh[k]=s;}}
static void ap4(D*b,I st_,const I*len,D idx,D*x,I n){for(I j=0;j<4;j++){I d=len[j],q=(I)((long long)idx%d);D*c=b+j*st_;for(I i=0;i<n;i++){D wd=c[q],w=x[i]+0.55*wd;c[q]=w;x[i]=-0.55*w+wd;if(++q==d)q=0;}}}
// K lines: read (some with a gliding delay), one-pole, two gains. mm: which glide a line has (-1 none); of / tg: glide now and its targets (rows of G, one per 16 samples)
static void lines(const D*buf,I len,D idx,const I*dly,I K,const I*mm,I on,D*of,D*md,const D*tg,I G,const D*gb,const D*ga,D*lp,D aF,D(*y)[N_+2],I n){static D ta[N_+2],tb[N_+2];I mask=len-1,id=(I)(long long)idx;V a=sp(aF);
  for(I j=0;j<K;j+=2){const D*v[2];for(I c=0;c<2;c++){const D*b=buf+(j+c)*len;D*o=c?tb:ta;I q=mm[j+c];
      if(on&&q>=0){D w=of[q],m=md[q];const D*u=tg+q;for(I i=0;i<n;i++){if(((id+i)&15)==0){m=(*u-w)*0.0625;u+=G;}w+=m;D r=(idx+i)-dly[j+c]-w,f=flo(r),fr=r-f;I i0=(I)(long long)f;o[i]=b[i0&mask]*(1-fr)+b[(i0+1)&mask]*fr;}of[q]=w;md[q]=m;v[c]=o;}
      else v[c]=rp(b,mask,id-dly[j+c],o,n);}
    V l=ld(lp+j),g=ld(gb+j),h=ld(ga+j);const D*A=v[0],*B=v[1];D*R ya=y[j],*R yb=y[j+1];for(I i=0;i<n;i++){V x=mk(A[i],B[i]);l=add(l,mul(a,sub(x,l)));V o=add(mul(g,x),mul(h,l));ya[i]=x0_(o);yb[i]=x1_(o);}st(lp+j,l);}}
static void had8t(D(*w)[N_+2],I n){for(I i=0;i<n;i+=2){V a=ld(w[0]+i),b=ld(w[1]+i),c=ld(w[2]+i),d=ld(w[3]+i),e=ld(w[4]+i),f=ld(w[5]+i),g=ld(w[6]+i),h=ld(w[7]+i),t;
#define B2(p,q) t=p;p=add(t,q);q=sub(t,q);
  B2(a,b)B2(c,d)B2(e,f)B2(g,h)B2(a,c)B2(b,d)B2(e,g)B2(f,h)B2(a,e)B2(b,f)B2(c,g)B2(d,h)
  st(w[0]+i,a);st(w[1]+i,b);st(w[2]+i,c);st(w[3]+i,d);st(w[4]+i,e);st(w[5]+i,f);st(w[6]+i,g);st(w[7]+i,h);}}
// U D2 U D1 U of 8 lines (Hadamard / sqrt 8 and short delays) over a block, in place
static void vfmt(D(*w)[N_+2],D*v1,D*v2,I L,const I*d1,const I*d2,I id,I n){static D tmp[N_+2];I M=L-1;V nf=sp(0.35355339059327373);
  for(I j=0;j<8;j++)for(I i=0;i<n;i+=2)st(w[j]+i,mul(ld(w[j]+i),nf));had8t(w,n);
  for(I p=0;p<2;p++){D*v=p?v2:v1;const I*d=p?d2:d1;for(I j=0;j<8;j++){D*b=v+j*L;wr2(b,M,id,w[j],n);const D*x=rp(b,M,id-d[j],tmp,n);for(I i=0;i+1<n;i+=2)st(w[j]+i,mul(ld(x+i),nf));if(n&1)w[j][n-1]=x[n-1]*0.35355339059327373;}had8t(w,n);}}
// three-band coherence of the wet pair: z = {cm1, cs1, cm2, cs2}, c = a1 a2 mLo mMid sLo sMid; out: M, S
static inline V coh3(V w,V*z1,V*z2,const D*c){V x=mk(0.5*(x0_(w)+x1_(w)),0.5*(x0_(w)-x1_(w)));*z1=add(*z1,mul(sp(c[0]),sub(x,*z1)));*z2=add(*z2,mul(sp(c[1]),sub(x,*z2)));
  return add(add(mul(mk(c[2],c[4]),*z1),mul(mk(c[3],c[5]),sub(*z2,*z1))),sub(x,*z2));}
X void cpl(const I*t,const D*P,D*S,D idx,I n,I on){
  static D sm[N_+2],ss[N_+2],eL[N_+2],eR[N_+2],fm[N_+2],fs[N_+2],y[16][N_+2],lL[N_+2],lR[N_+2],aL[N_+2],aR[N_+2],b1[N_+2],b2[N_+2];
  const D*xl=TP(0),*xr=TP(1);D*ol=TP(2),*or_=TP(3);I id=(I)(long long)idx;
  { D lM=S[0],lS=S[1],eF=S[2],eS=S[3],du=S[4],ad=P[7];D*d=S+32;I cn=(I)S[40];
    for(I i=0;i<n;i++){D m=0.5*(xl[i]+xr[i]),s=0.5*(xl[i]-xr[i]);lM+=P[0]*(m-lM);lS+=P[1]*(s-lS);D mh=m-lM,sh=s-lS,pw=mh*mh+sh*sh;eF+=P[2]*(pw-eF);eS+=P[3]*(pw-eS);
      D tt=(eF/(eS+1e-12)-2.0)*(1.0/3);tt=c01(tt);D tg=1-P[4]*tt;du+=(tg<du?P[5]:P[6])*(tg-du);D ga=1.0;
      if(ad>1e-6){d[0]+=P[28]*(xl[i]-d[0]);d[2]+=P[29]*(xl[i]-d[2]);d[1]+=P[28]*(xr[i]-d[1]);d[3]+=P[29]*(xr[i]-d[3]);
        if((cn++&7)==0){D f=d[2]-d[0],g=d[3]-d[1];if(f*f+g*g>1e-6){d[4]+=P[30]*(f*f-d[4]);d[5]+=P[30]*(g*g-d[5]);d[6]+=P[30]*(f*g-d[6]);D u=c01(1-hyp(d[4]-d[5],2*__builtin_fabs(d[6]))/(d[4]+d[5]+1e-18)),ex=c01((u-0.25)/0.55);d[7]+=P[31]*(p10((-4.5*ad*ex)/20)-d[7]);}}
        ga=d[7];}
      sm[i]=mh*du*ga;ss[i]=sh*du*ga;}
    S[0]=lM;S[1]=lS;S[2]=eF;S[3]=eS;S[4]=du;S[40]=cn&7;}
  { V w=ld(S+5),a=sp(P[8]);for(I i=0;i<n;i++){D sl=sm[i]+ss[i],sr=sm[i]-ss[i];w=add(w,mul(a,sub(mk(P[9]*sl+P[10]*sr,P[10]*sl+P[9]*sr),w)));b1[i]=x0_(w);b2[i]=x1_(w);}st(S+5,w);
    wr2(TP(4),t[6],id,b1,n);wr2(TP(5),t[6],id,b2,n);ertaps(TP(4),TP(5),t[6],id,TP(7),TP(8),10,eL,eR,n);}
  wr2(TP(9),t[11],id,sm,n);wr2(TP(10),t[11],id,ss,n);{const D*p=rp(TP(9),t[11],id-t[12],b1,n),*q=rp(TP(10),t[11],id-t[12],b2,n);for(I i=0;i<n;i++){fm[i]=p[i];fs[i]=q[i];}}
  ap4(TP(13),t[14],(const I*)t[15],idx,fm,n);ap4(TP(13)+4*t[14],t[14],(const I*)t[15]+4,idx,fs,n);
  D*buf=TP(16);I len=t[17],gm=len-1;const D*G=TP(19);lines(buf,len,idx,(const I*)t[18],16,(const I*)t[20],on,TP(21),TP(22),TP(23),8,G,G+16,TP(24),P[11],y,n);
  const D*oA=G+32,*oB=G+40,*iM=G+48,*iS=G+56;
  for(I i=0;i<n;i+=2){V a=sp(0.0),b=a;for(I j=0;j<8;j++){V v=ld(y[j]+i);a=add(a,mul(sp(oA[j]),v));b=add(b,mul(sp(oB[j]),v));}st(lL+i,a);st(lR+i,b);}
  {const I*d1=(const I*)t[27],*d2=(const I*)t[28];I L=t[29];vfmt(y,TP(25),TP(26),L,d1,d2,id,n);vfmt(y+8,TP(25)+8*L,TP(26)+8*L,L,d1+8,d2+8,id,n);}
  D cA=P[12],cB=P[13],lv=P[14],lS=P[15];
  for(I k=0;k<8;k++){D*A=buf+k*len,*B=buf+(k+8)*len,ik=iS[k]*lS;for(I i=0;i<n;i++){I q=id+i,wp=q&gm;D ti=q&1?1e-18:-1e-18,q1=y[k][i],q2=y[k+8][i];A[wp]=(cB*q1-cA*q2)+(iM[k]*fm[i]+ik*fs[i])*lv+ti;B[wp]=(cA*q1+cB*q2)+ti;}}
  { D hM=S[7],hS=S[8];for(I i=0;i<n;i++){hM+=P[16]*(sm[i]-hM);hS+=P[16]*(ss[i]-hS);D a=sm[i]-hM,b=ss[i]-hS;b1[i]=a+b;b2[i]=a-b;}S[7]=hM;S[8]=hS;I hm=t[32];wr2(TP(30),hm,id,b1,n);wr2(TP(31),hm,id,b2,n);
    for(I i=0;i<n;i++)aL[i]=aR[i]=0;const D*T=TP(33);for(I k=0;k<12;k++,T+=4){const D*p=rp(TP(30),hm,id-(I)T[0],b1,n),*q=rp(TP(31),hm,id-(I)T[2],b2,n);D g=T[1],h=T[3];for(I i=0;i<n;i++)aL[i]+=g*p[i];for(I i=0;i<n;i++)aR[i]+=h*q[i];}}
  V u1=ld(S+10),u2=ld(S+12),w1=ld(S+14),w2=ld(S+16),c1=ld(S+28),c2=ld(S+30),l=sp(P[17]),a1=sp(P[19]),a2=sp(P[20]);D*F_=S+18,*E=S+21,*g=S+24,dp=P[18];
  for(I i=0;i<n;i++){V x=mk(xl[i],xr[i]),w=add(mk(lL[i],lR[i]),mul(mk(aL[i],aR[i]),l));
    if(dp>0){u1=add(u1,mul(a1,sub(x,u1)));u2=add(u2,mul(a2,sub(x,u2)));w1=add(w1,mul(a1,sub(w,w1)));w2=add(w2,mul(a2,sub(w,w2)));
      if((i&7)==0){V b[3]={u1,sub(u2,u1),sub(x,u2)};D r1=0;for(I j=0;j<3;j++){V q=mul(b[j],b[j]);D p=0.5*(x0_(q)+x1_(q));F_[j]+=P[32+j]*(p-F_[j]);E[j]+=P[35+j]*(p-E[j]);D t2=c01((F_[j]/(E[j]+1e-14)-1.8)*0.5),te=0.35*r1;if(t2>te)te=t2;r1=t2;D tg=1-dp*te;g[j]+=(tg<g[j]?P[21]:P[38+j])*(tg-g[j]);}}
      w=add(add(mul(sp(g[2]),w),mul(sp(g[0]-g[1]),w1)),mul(sp(g[1]-g[2]),w2));}
    V m=coh3(w,&c1,&c2,P+22);D M=x0_(m),Z=x1_(m);ol[i]=xl[i]+eL[i]+(M+Z);or_[i]=xr[i]+eR[i]+(M-Z);}
  st(S+10,u1);st(S+12,u2);st(S+14,w1);st(S+16,w2);st(S+28,c1);st(S+30,c2);
}
// five complementary bands of both channels (one-poles a[4], states s: 4 pairs)
static inline void bank5(const D*a,V*s,V x,V*b){V p=sp(0.0);for(I j=0;j<4;j++){s[j]=add(s[j],mul(sp(a[j]),sub(x,s[j])));b[j]=sub(s[j],p);p=s[j];}b[4]=sub(x,p);}
// sums l*l, r*r, l*r per band (q: 5 + 5 + 5)
X void bands5(const D*a,D*s,const D*l,const D*r,D*q,I n){V z[4],b[5],e[5];D x[5];for(I j=0;j<4;j++)z[j]=ld(s+2*j);for(I j=0;j<5;j++){e[j]=sp(0.0);x[j]=0;}
  for(I i=0;i<n;i++){bank5(a,z,mk(l[i],r[i]),b);for(I j=0;j<5;j++){e[j]=add(e[j],mul(b[j],b[j]));x[j]+=x0_(b[j])*x1_(b[j]);}}
  for(I j=0;j<4;j++)st(s+2*j,z[j]);for(I j=0;j<5;j++){q[j]=x0_(e[j]);q[5+j]=x1_(e[j]);q[10+j]=x[j];}}
// Pro 23 up to the guard. Returns the largest attack ratio of bands 1..3
X D p23(const I*t,const D*P,D*S,const D*tg_,D*q,D idx,I n,I vt){
  static D cm[N_+2],eA[N_+2],eB[N_+2],cL[N_+2],cR[N_+2],eL[N_+2],eR[N_+2],gE[N_+2],gC[N_+2],pA[N_+2],pB[N_+2],y[8][N_+2],w[8][N_+2],hh[N_+2],mx[N_+2],lL[N_+2],lR[N_+2],b1[N_+2],b2[N_+2];
  const D*xl=TP(0),*xr=TP(1);D*ol=TP(2),*or_=TP(3);I id=(I)(long long)idx,ml=t[4],rq=t[5];const I*lag=(const I*)t[6];D pk=0;
  { V p1=ld(S),p2=ld(S+2),q1=ld(S+4),q2=ld(S+6),z[4],e[5],ms=ld(S+16),b[5];D rm=S[18],pL=S[19],pR=S[20],uD=S[21],e16=S[22],e2=S[23],mV=S[24],mM=S[25],mD=S[26];D*c=S+27,*rL=S+34,*rR=S+66,*aF=S+100,*aS=S+105,*dg=S+110,*cu=S+116,x[5];
    for(I j=0;j<4;j++)z[j]=ld(S+8+2*j);for(I j=0;j<5;j++){e[j]=sp(0.0);x[j]=0;}
    const D*T0=P+20;D gs=P[12],lp1L=S[32],lp1R=S[33],ac=P[13],cz0=S[122],cz1=S[123],cz2=S[124],cz3=S[125];const D*k0=P+40,*k1=P+45;
    for(I i=0;i<n;i++){V in=mk(xl[i],xr[i]);D mid=0.5*(xl[i]+xr[i]),sd=0.5*(xl[i]-xr[i]);V m2=mk(mid,sd);ms=add(ms,mul(sp(P[11]),sub(mul(m2,m2),ms)));rm+=P[11]*(0.5*(xl[i]*xl[i]+xr[i]*xr[i])-rm);
      BQ(P,p,u,in)BQ(P+5,q,f,u)
      if(((id+i)&3)==0){rL[rq]=x0_(f);rR[rq]=x1_(f);I cp=rq-ml;D fl_=rL[cp&31],fr=rR[cp&31],pw=fl_*fl_+fr*fr;
        if(pw>1e-7){pL+=P[14]*(fl_*fl_-pL);pR+=P[14]*(fr*fr-pR);D mxc=0;for(I k=0;k<5;k++){D v=fl_*rR[(cp-lag[k])&31];c[k]+=P[14]*(v-c[k]);D av=__builtin_fabs(c[k]);if(av>mxc)mxc=av;}
          uD=c01(1.0-hyp(pL-pR,2*mxc)/(pL+pR+1e-18));D en=sq(0.5*pw);e16+=P[15]*(en-e16);e2+=P[16]*(en-e2);D be=e16-e2;mV+=P[17]*(be*be-mV);mM+=P[17]*(en-mM);mD=c01(sq(mV>0?mV:0)/(mM+1e-6));}
        rq=(rq+1)&31;}
      bank5(P+30,z,in,b);for(I j=1;j<5;j++){e[j]=add(e[j],mul(b[j],b[j]));x[j]+=x0_(b[j])*x1_(b[j]);}
      for(I k=0;k<6;k++)cu[k]+=gs*(T0[k]-cu[k]);gE[i]=cu[0];gC[i]=cu[1];V sE=sp(0.0),sL=sE;
      for(I j=0;j<5;j++){V v=mul(b[j],b[j]);D pw=0.5*(x0_(v)+x1_(v));aF[j]+=P[34]*(pw-aF[j]);aS[j]+=P[35]*(pw-aS[j]);D ra=aF[j]/(aS[j]+1e-12);if(j>=1&&j<=3&&ra>pk)pk=ra;D tr=c01((ra-2.0)/3.0),dt=1.0-P[36]*tr;dg[j]+=(dt<dg[j]?P[37]:P[38])*(dt-dg[j]);
        if(j>=1){V d=mul(b[j],sp(dg[j]));sE=add(sE,mul(d,sp(j==4?0.55:1.0)));sL=add(sL,mul(d,sp(cu[1+j])));}}
      D sa=x0_(sE),sb=x1_(sE);lp1L+=ac*((0.85*sa+0.15*sb)-lp1L);lp1R+=ac*((0.15*sa+0.85*sb)-lp1R);eA[i]=lp1L;eB[i]=lp1R;pA[i]=x0_(sL);pB[i]=x1_(sL);
      D v=mid*dg[2],o=k0[0]*v+cz0;cz0=k0[1]*v-k0[3]*o+cz1;cz1=k0[2]*v-k0[4]*o;D r=k1[0]*o+cz2;cz2=k1[1]*o-k1[3]*r+cz3;cz3=k1[2]*o-k1[4]*r;cm[i]=r;}
    st(S,p1);st(S+2,p2);st(S+4,q1);st(S+6,q2);for(I j=0;j<4;j++)st(S+8+2*j,z[j]);st(S+16,ms);S[18]=rm;S[19]=pL;S[20]=pR;S[21]=uD;S[22]=e16;S[23]=e2;S[24]=mV;S[25]=mM;S[26]=mD;S[32]=lp1L;S[33]=lp1R;S[122]=cz0;S[123]=cz1;S[124]=cz2;S[125]=cz3;((I*)t)[5]=rq;
    for(I j=0;j<5;j++){q[j]=x0_(e[j]);q[5+j]=x1_(e[j]);q[10+j]=x[j];}}
  D*cr=TP(7);wr2(cr,t[8],id,cm,n);ertaps(cr,cr,t[8],id,TP(9),TP(10),4,cL,cR,n);
  wr2(TP(11),t[13],id,eA,n);wr2(TP(12),t[13],id,eB,n);ertaps(TP(11),TP(12),t[13],id,TP(14),TP(15),8,eL,eR,n);
  wr2(TP(16),t[18],id,pA,n);wr2(TP(17),t[18],id,pB,n);{const D*p=rp(TP(16),t[18],id-t[19],b1,n),*r=rp(TP(17),t[18],id-t[19],b2,n);for(I i=0;i<n;i++){D a=p[i],b=r[i];pA[i]=0.5*(a+b);pB[i]=0.5*(a-b);}}
  ap4(TP(20),t[21],(const I*)t[22],idx,pA,n);ap4(TP(20)+4*t[21],t[21],(const I*)t[22]+4,idx,pB,n);
  D*buf=TP(23);I len=t[24],gm=len-1;const D*G=TP(26);lines(buf,len,idx,(const I*)t[25],8,(const I*)t[27],1,TP(28),TP(29),tg_,4,G,G+8,TP(30),P[39],y,n);
  const D*iM=G+16,*iS=G+24,*oA=G+32,*oB=G+40;
  for(I i=0;i<n;i+=2){V s=sp(0.0),a=s,b=s;for(I j=0;j<8;j++){V v=ld(y[j]+i);s=add(s,v);a=add(a,mul(sp(oA[j]),v));b=add(b,mul(sp(oB[j]),v));}st(hh+i,mul(sp(0.25),s));st(lL+i,a);st(lR+i,b);}
  D m=S[126];I k=0;if(m!=0||vt){for(;k<n;){if(m!=vt){if(vt>m){m+=S[127];if(m>1)m=1;}else{m-=S[127];if(m<0)m=0;}}mx[k++]=m;if(m==0&&!vt)break;}
    for(I j=0;j<8;j++)for(I i=0;i<k;i++)w[j][i]=y[j][i];vfmt(w,TP(31),TP(32),t[35],(const I*)t[33],(const I*)t[34],id,k);S[126]=m;if(m==0)for(I i=0;i<8*t[35];i++)TP(31)[i]=TP(32)[i]=0;}
  for(I j=0;j<8;j++){D*b=buf+j*len;for(I i=0;i<n;i++){I u=id+i;D f=y[j][i]-hh[i];if(i<k)f=mx[i]==1?w[j][i]:mx[i]*w[j][i]+(1-mx[i])*f;b[u&gm]=f+(iM[j]*pA[i]+iS[j]*pB[i])+(u&1?1e-18:-1e-18);}}
  V c1=ld(S+128),c2=ld(S+130);D nm=P[50];
  for(I i=0;i<n;i++){V o=coh3(mk(lL[i],lR[i]),&c1,&c2,P+51);D M=x0_(o),Z=x1_(o);ol[i]=ol[i]+(cL[i]*nm)*gC[i]+eL[i]*gE[i]+(M+Z);or_[i]=or_[i]+(cR[i]*nm)*gC[i]+eR[i]*gE[i]+(M-Z);}
  st(S+128,c1);st(S+130,c2);return pk;
}
