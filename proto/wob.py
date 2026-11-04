import numpy as np, wave, sys
from scipy import signal
sr=48000
def load(p):
    w=wave.open(p); return np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').astype(np.float64)/32768
def track(x, lo=150, hi=900):
    N=8192; hop=480
    f,t,S=signal.stft(x,sr,nperseg=N,noverlap=N-hop); S=np.abs(S)
    band=np.where((f>=lo)&(f<=hi))[0]
    est=np.full(len(t),np.nan); conf=np.zeros(len(t)); prev=None
    for j in range(len(t)):
        col=S[band,j]
        if prev is not None:   # follow the ridge within +-4 %
            win=np.where(np.abs(f[band]-prev)<=prev*0.04)[0]
            k=band[win[np.argmax(col[win])]] if len(win) else band[np.argmax(col)]
        else: k=band[np.argmax(col)]
        if S[k,j] < 4*np.median(col): prev=None; continue
        a,b,c=np.log(S[k-1:k+2,j]+1e-12); fr=f[k]+0.5*(a-c)/(a-2*b+c)*(f[1]-f[0])
        est[j]=fr; conf[j]=S[k,j]/np.median(col); prev=fr
    return t,est,conf
def wobble(t,est,label):
    c=1200*np.log2(est)
    ok=~np.isnan(c)
    # fast wobble: deviation from a 250 ms moving average, only on runs of >= 1 s of continuous tracking
    res=[]; i=0
    while i<len(c):
        if not ok[i]: i+=1; continue
        j=i
        while j<len(c) and ok[j]: j+=1
        if j-i>=100:
            seg=c[i:j]; tr=np.convolve(seg,np.ones(25)/25,'same'); r=(seg-tr)[12:-12]
            res.append(r)
        i=j
    if not res: print(label,'no steady runs'); return
    r=np.concatenate(res)
    F=np.abs(np.fft.rfft(r*np.hanning(len(r)))); fr=np.fft.rfftfreq(len(r),0.01); m=(fr>0.5)&(fr<40)
    top=fr[m][np.argsort(F[m])[::-1][:3]]
    print(f"{label:30s} tracked {sum(len(x) for x in res)/100:5.1f} s; pitch wobble around 250 ms trend: rms {np.std(r):5.1f} cents, p95 {np.percentile(np.abs(r),95):5.1f} cents; strongest wobble rates {', '.join(f'{v:.1f}' for v in top)} Hz")
for label,p,a,b in [('FH6 reference (top-speed run)','ref.wav',15,41),('FH6 reference (whole clip)','ref.wav',0,80),('FH2 0.1.11 clip (whole)','fh2.wav',0,125)]:
    x=load(sys.argv[1]+'/'+p)[int(a*sr):int(b*sr)]
    t,e,c=track(x); wobble(t,e,label)
