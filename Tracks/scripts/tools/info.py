import sys, numpy as np, soundfile as sf
for fn in sys.argv[1:]:
    x,sr=sf.read(fn); x=x if x.ndim==1 else x.mean(1)
    env=np.convolve(abs(x),np.ones(441)/441,'same'); on=env>0.2*env.max(); d=np.diff(on.astype(int)); st=list(np.where(d==1)[0]/sr); en=list(np.where(d==-1)[0]/sr)
    if on[0]: st=[0.0]+st
    if on[-1]: en=en+[len(x)/sr]
    seg=[(round(a,2),round(b,2)) for a,b in zip(st,en) if b-a>0.08]
    X=np.abs(np.fft.rfft(x*np.hanning(len(x))))**2; f=np.fft.rfftfreq(len(x),1/sr); c=np.cumsum(X)/X.sum(); m=f>40
    print(fn,'%.2fs'%(len(x)/sr),'peak %.0f Hz median-energy %.0f Hz'%(f[m][np.argmax(X[m])],f[np.searchsorted(c,.5)]),'loud parts',seg[:10])
