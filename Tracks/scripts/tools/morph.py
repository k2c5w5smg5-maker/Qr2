import sys, subprocess, numpy as np, soundfile as sf
HC='/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_hyb_check_artefacts/Release/skweepy_hyb_check'
out=sys.argv[1]
def load(fn):
    x,sr=sf.read(fn); return (x if x.ndim==1 else x.mean(1)),sr
A,sr=load('a.wav'); B,_=load('b.wav'); dur=max(len(A),len(B))/sr
def spec(x):
    X=np.abs(np.fft.rfft(x*np.hanning(len(x))))**2; f=np.fft.rfftfreq(len(x),1/sr); c=np.cumsum(X)/X.sum(); m=f>40
    return f[m][np.argmax(X[m])], f[np.searchsorted(c,.5)]
def render(mix,note,name):
    atk=1 if mix>=0.5 else 0
    open(name+'.score','w').write(f"bpm 60\nsound A a.wav\nsound B b.wav\nparam cyc_mode 3\nparam loop_mode 0\nparam release 40\nparam master 0.5\nparam cyc_mix {mix}\nparam pitch_mix {mix}\nparam amp_mix {mix}\nparam atk_mix {atk}\nnote 0 {dur:.2f} {note} 110\nlength {dur+0.6:.2f}\n")
    subprocess.run([HC,'--render',name+'.score',name+'.wav'],stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,timeout=90)
    x,_=load(name+'.wav'); return x[:int((dur+0.3)*sr)]
def natural(mix,orig):
    x=render(mix,60,'probe'); return 60+12*np.log2(spec(orig)[0]/spec(x)[0])
na,nb=natural(0,A),natural(1,B); print('natural notes: A %.1f  B %.1f'%(na,nb))
def lvl(y,t=0.25):
    y=y*(t/np.sqrt((y[np.abs(y)>0.05*abs(y).max()]**2).mean()))
    if abs(y).max()>0.95: y=np.tanh(y*1.2); y*=0.97/abs(y).max()
    return y
gap=lambda s: np.zeros(int(sr*s))
parts=[lvl(A),gap(.5),lvl(B),gap(.7)]
print('A original: peak %.0f Hz, energy centre %.0f Hz, %.2fs'%(*spec(A),len(A)/sr)); print('B original: peak %.0f Hz, energy centre %.0f Hz, %.2fs'%(*spec(B),len(B)/sr))
for m in (0.25,0.5,0.75):
    n=int(round(na+(nb-na)*m)); x=render(m,n,'m%d'%(m*100)); snd=(abs(x)>0.05*abs(x).max()).sum()/sr
    print('%d%%: note %d, peak %.0f Hz, energy centre %.0f Hz, sounding %.2fs, raw peak %.2f'%(m*100,n,*spec(x),snd,abs(x).max())); parts+=[lvl(x),gap(.5)]
y=np.concatenate(parts); sf.write('all.wav',np.stack([y,y],1),sr); print('length %.1fs, clipped samples %d'%(len(y)/sr,(abs(y)>0.999).sum()))
subprocess.run(['ffmpeg','-loglevel','error','-y','-i','all.wav','-b:a','256k',out])
r=subprocess.run(['ffmpeg','-hide_banner','-i','all.wav','-af','ebur128','-f','null','-'],capture_output=True,text=True).stderr; print([l.strip() for l in r.splitlines() if 'I:' in l][-1])
