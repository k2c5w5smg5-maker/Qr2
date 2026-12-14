import sys, subprocess, numpy as np, soundfile as sf
from scipy.signal import stft, istft
out=sys.argv[1]
def load(fn):
    x,sr=sf.read(fn); return (x if x.ndim==1 else x.mean(1)),sr
A,sr=load('a.wav'); B,_=load('b.wav'); n=max(len(A),len(B)); A=np.pad(A,(0,n-len(A))); B=np.pad(B,(0,n-len(B)))
N=2048; H=N*3//4
_,_,SA=stft(A,sr,nperseg=N,noverlap=H); _,_,SB=stft(B,sr,nperseg=N,noverlap=H)
def env(S,keep=40):                       # smooth outline of each frame's spectrum (its tone colour), pitch detail removed
    L=np.log(np.abs(S)+1e-7); c=np.fft.irfft(L,axis=0); c[keep:-keep]=0; return np.fft.rfft(c,axis=0).real
EA,EB=env(SA),env(SB)
exc=SA/np.exp(EA)                         # A's pitch and fine detail with its tone colour taken off
f=np.fft.rfftfreq(n,1/sr)
def peaks(x):
    X=np.abs(np.fft.rfft(x*np.hanning(len(x))))**2; c=np.cumsum(X)/X.sum(); m=f>40
    return f[m][np.argmax(X[m])], f[np.searchsorted(c,.5)], X
band=lambda X,p: 100*X[(f>p*0.94)&(f<p*1.06)].sum()/X.sum()
def lvl(y,t=0.25):
    y=y*(t/np.sqrt((y[np.abs(y)>0.05*abs(y).max()]**2).mean()))
    if abs(y).max()>0.95: y=np.tanh(y*1.2); y*=0.97/abs(y).max()
    return y
gap=lambda s: np.zeros(int(sr*s)); parts=[lvl(A),gap(.5),lvl(B),gap(.7)]
pa,ca,XA=peaks(A); pb,cb,XB=peaks(B)
print('A: pitch peak %.0f Hz, centre %.0f | B: pitch peak %.0f Hz, centre %.0f'%(pa,ca,pb,cb))
for m in (0.33,0.66,1.0):
    _,y=istft(exc*np.exp((1-m)*EA+m*EB),sr,nperseg=N,noverlap=H); y=y[:n]; p,c,X=peaks(y)
    print('%d%%: strongest %.0f Hz, centre %.0f Hz, energy at A pitch %.0f%%, at B pitch %.1f%%'%(m*100,p,c,band(X,pa),band(X,pb))); parts+=[lvl(y),gap(.5)]
y=np.concatenate(parts); sf.write('fuse.wav',np.stack([y,y],1),sr); print('length %.1fs clipped %d'%(len(y)/sr,(abs(y)>0.999).sum()))
subprocess.run(['ffmpeg','-loglevel','error','-y','-i','fuse.wav','-b:a','256k',out])
r=subprocess.run(['ffmpeg','-hide_banner','-i','fuse.wav','-af','ebur128','-f','null','-'],capture_output=True,text=True).stderr; print([l.strip() for l in r.splitlines() if 'I:' in l][-1])
