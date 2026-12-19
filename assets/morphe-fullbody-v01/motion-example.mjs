const bound=(v,a=0,b=1)=>Math.min(b,Math.max(a,v)),pi=Math.PI,si=Math.sin;
export function values(t,mode){
 let a={},step=si(t*1.26),b=si(t*1.63),s=si(t*.92),talk=mode==='talk',act=mode==='move',wave=si(2.4*t),k=act?1:0
 let blink=Math.max(...[1.6,4.7,5.04,8.7].map(z=>Math.exp(-(((t%10.6-z)/.074)**2))))
 let y=si(t*.72)*.57+si(t*1.54)*.25
 let tilt=Math.max(0,si(t*.62))**6
 Object.assign(a,{Breath:.5+.47*b,BodyX:(act?.86:.49)*s,BodyZ:(act?1.75:.63)*s,HeadX:y,HeadY:si(t*1.6)*.34+(talk?.31*si(5*t):0),HeadZ:2.85*tilt-.54*s,EyeOpenL:1-blink,EyeOpenR:1-blink,EyeBallX:.49*si(t*.72+.44)+.25*si(2.13*t),EyeBallY:.32*si(t*1.3),BrowL:talk?-.54*si(3*t):b*.17,BrowR:talk?-.42*si(3*t):b*.17,MouthOpen:talk?bound(.59+.31*si(12*t)+.17*si(t*19))*bound(1.2+1.5*si(t*2)):0,HairSwing:.53*si(t*.92-.8)+.22*si(t*2.1),Fringe:.32*si(t*1.65-.9),Curl:.37*si(2*t)+.27*si(t*3.5),Phones:.19*si(t*1.7)})
 for(let side of ['L','R']){
 let z=side==='L'?1:-1,phase=side==='L'?0:pi,f=(1+si(t*2.4+phase))*.5,lift=act?Math.max(0,si(t*2.4+phase))**2:0
 a['Arm'+side]=act?2+10*f:.58+.6*z*step
 a['Elbow'+side]=act?1+14*Math.pow(f,2):1.6+1.5*si(1.3*t+phase-.68)
 a['Wrist'+side]=act?11*si(3*t+phase):2.8*si(t*1.4+phase-1)
 let leg=act?4.2*lift:0
 a['Thigh'+side]=leg-.69*s*z
 a['Knee'+side]=leg*1.61
 a['Ankle'+side]=leg*1.1+.69*s*z
 a['Foot'+side]=act?-6.5*lift:si(t*1.16+phase)*.6
 a['Lift'+side]=lift
 }return a
}
