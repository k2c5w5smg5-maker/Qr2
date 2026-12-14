import sys, subprocess, numpy as np, soundfile as sf
from scipy.signal import stft, istft
out=sys.argv[1]
def load(fn):
    x,sr=sf.read(fn); return (x if x.ndim==1 else x.mean(1)),sr
A,sr=load('a.wav'); B,_=load('b.wav'); n=max(len(A),len(B)); A=np.pad(A,(0,n-len(A))); B=np.pad(B,(0,n-len(B)))
rms=lambda x: np.sqrt((x**2).mean()); B=B*rms(A)/rms(B)
N=2048; _,_,SA=stft(A,sr,nperseg=N,noverlap=N*3//4); _,_,SB=stft(B,sr,nperseg=N,noverlap=N*3//4)
fl=1e-3*max(abs(SA).max(),abs(SB).max()); ma,mb=np.maximum(abs(SA),fl),np.maximum(abs(SB),fl)
def peaks(x):
    X=np.abs(np.fft.rfft(x*np.hanning(len(x))))**2; f=np.fft.rfftfreq(len(x),1/sr); c=np.cumsum(X)/X.sum(); m=f>40
    return f[m][np.argmax(X[m])], f[np.searchsorted(c,.5)], X
def lvl(y,t=0.25):
    y=y*(t/np.sqrt((y[np.abs(y)>0.05*abs(y).max()]**2).mean()))
    if abs(y).max()>0.95: y=np.tanh(y*1.2); y*=0.97/abs(y).max()
    return y
gap=lambda s: np.zeros(int(sr*s)); parts=[lvl(A),gap(.5),lvl(B),gap(.7)]
pa,ca,XA=peaks(A); pb,cb,XB=peaks(B); f=np.fft.rfftfreq(n,1/sr)
band=lambda X,p: X[(f>p*0.94)&(f<p*1.06)].sum()/X.sum()
print('A: peak %.0f Hz centre %.0f Hz | B: peak %.0f Hz centre %.0f Hz'%(pa,ca,pb,cb))
for m in (0.25,0.5,0.75):
    mag=np.exp((1-m)*np.log(ma)+m*np.log(mb)); mag=np.where(mag<=fl*1.01,0,mag); ph=np.angle((1-m)*SA+m*SB)
    _,y=istft(mag*np.exp(1j*ph),sr,nperseg=N,noverlap=N*3//4); y=y[:n]; p,c,X=peaks(y)
    print('%d%%: centre %.0f Hz, strongest %.0f Hz, energy at A\'s own peak %.0f%%, at B\'s own peak %.0f%%'%(m*100,c,p,100*band(X,pa),100*band(X,pb))); parts+=[lvl(y),gap(.5)]
y=np.concatenate(parts); sf.write('spec.wav',np.stack([y,y],1),sr); print('length %.1fs clipped %d'%(len(y)/sr,(abs(y)>0.999).sum()))
subprocess.run(['ffmpeg','-loglevel','error','-y','-i','spec.wav','-b:a','256k',out])
r=subprocess.run(['ffmpeg','-hide_banner','-i','spec.wav','-af','ebur128','-f','null','-'],capture_output=True,text=True).stderr; print([l.strip() for l in r.splitlines() if 'I:' in l][-1])
