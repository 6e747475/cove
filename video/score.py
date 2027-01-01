# The soundtrack for the product film: original music and effects, made only from sine tones and shaped noise.
# 120 beats a minute, like the cut. Writes 48 kHz stereo, 16 bit.
import sys,numpy as np
sr=48000;total=54.0;n=int(total*sr);beat=.5;rng=np.random.default_rng(5)
def note(name):
    k={'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}[name[0]]+(1 if '#' in name else -1 if 'b' in name[1:] else 0);return 440*2**((k+12*(int(name[-1])+1)-69)/12)
class Bus:
    def __init__(s):s.x=np.zeros((n+sr*6,2))
    def put(s,at,y,gain=1,pan=0):
        if y.ndim==1:a=(pan+1)*np.pi/4;y=np.stack([y*np.cos(a),y*np.sin(a)],1)*1.41
        i=int(round(at*sr));j=min(len(s.x),i+len(y))
        if i<0:y=y[-i:];i=0
        s.x[i:j]+=gain*y[:j-i]
drums,bass,keys,pad,fx,room,hall=[Bus() for _ in range(7)]
def T(d):return np.arange(int(d*sr))/sr
def spectrum(y,shape):                                     # A fixed filter, drawn as a curve over frequency.
    f=np.fft.rfftfreq(len(y),1/sr);return np.fft.irfft(np.fft.rfft(y,axis=0)*(shape(f) if y.ndim==1 else shape(f)[:,None]),len(y),axis=0)
low=lambda c,o=2:(lambda f:1/np.sqrt(1+(f/c)**(2*o)));high=lambda c,o=2:(lambda f:1/np.sqrt(1+(c/np.maximum(f,1))**(2*o)));band=lambda a,b,o=2:(lambda f:low(b,o)(f)*high(a,o)(f))
def swept(d,center,width,level,seed=0):                    # Noise whose color moves: whooshes and risers. All curves run from 0 to 1.
    r=np.random.default_rng(seed);size,hop=2048,512;count=int(d*sr/hop)+5;win=np.hanning(size+1)[:-1];out=np.zeros((count*hop+size,2));f=np.fft.rfftfreq(size,1/sr)
    for i in range(count):
        u=min(1,i*hop/(d*sr));c,w=center(u),width(u);mask=np.exp(-(np.log2(np.maximum(f,20)/c)/w)**2)*level(u)
        for ch in range(2):out[i*hop:i*hop+size,ch]+=np.fft.irfft(np.fft.rfft(r.standard_normal(size)*win)*mask)*win
    return out[:int(d*sr)]*.9
def tone(f,d,harm,decay,bright,attack=.002,detune=0,release=.02):  # Upper partials die sooner, the way a string or a bar does.
    t=T(d);y=np.zeros((len(t),2));k=1
    while k<=harm and f*k<15000:
        a=k**-bright*np.exp(-t*(1/decay)*(1+.42*(k-1)))
        for ch,s in ((0,-1),(1,1)):y[:,ch]+=a*np.sin(2*np.pi*f*k*(1+s*detune)*t+k*.7*(ch if detune else 0))
        k+=1
    env=np.minimum(1,t/attack)*np.clip((d-t)/release,0,1);return y*env[:,None]
def strings(freqs,d,attack,release,bright=1.7,harm=9,seed=1):   # A wide, slow chord.
    r=np.random.default_rng(seed);t=T(d);y=np.zeros((len(t),2))
    for f in freqs:
        for _ in range(3):
            for ch in range(2):
                g=f*(1+r.normal(0,.0021));p=r.uniform(0,6.28);wob=.0011*np.sin(2*np.pi*r.uniform(.15,.4)*t+p)
                for k in range(1,harm+1):
                    if g*k<9000:y[:,ch]+=k**-bright*np.sin(2*np.pi*g*k*(t+wob/6)+p*k)
    return y*(np.clip(t/attack,0,1)**1.5*np.clip((d-t)/release,0,1)**1.3)[:,None]/len(freqs)/2
# ---- Drums
t=T(.42);phase=np.cumsum(47+128*np.exp(-t*42)+34*np.exp(-t*11))/sr*2*np.pi
kick=np.tanh(1.9*np.sin(phase)*np.exp(-t*8.5)*np.clip((.42-t)/.06,0,1))+.20*spectrum(rng.standard_normal(len(t)),band(1800,6500))*np.exp(-t*420)
def snap(seed):
    r=np.random.default_rng(seed);t=T(.34);w=r.standard_normal((len(t),2));e=sum(g*np.exp(-np.maximum(0,t-o)*k)*(t>=o) for o,g,k in((0,.5,320),(.010,.7,300),(.021,1,46)))
    return spectrum(w,lambda f:band(900,7200,1.5)(f)*(1+1.5*np.exp(-((f-1750)/620)**2)))*e[:,None]*.55
def hat(d,seed):
    r=np.random.default_rng(seed);t=T(d*5);return spectrum(r.standard_normal((len(t),2)),high(7600,4))*np.exp(-t/d)[:,None]*np.minimum(1,t/.0008)[:,None]*.5
kicks=[]
def K(at,g=1):drums.put(at,kick,.80*g);kicks.append((at,g))
def S(at,g=1,seed=0):drums.put(at,snap(seed),.62*g);room.put(at,snap(seed),.26*g)
def Hh(at,g=1,d=.022,seed=0,pan=0):drums.put(at,hat(d,seed),.22*g)
def hit(at,g=1,deep=True):                                 # The big one: a falling sub, a crack and a long room.
    t=T(1.9);sub=np.tanh(1.6*np.sin(2*np.pi*np.cumsum(34+52*np.exp(-t*5.5))/sr))*np.exp(-t*2.5);drums.put(at,sub*np.minimum(1,t/.002),(.60 if deep else .34)*g)
    w=swept(1.1,lambda u:2600*(.06**u)+90,lambda u:1.5,lambda u:np.exp(-u*6),int(at*10));fx.put(at,w,.34*g);hall.put(at,w,.55*g);kicks.append((at,1.15*g))
# ---- Harmony: F, G, A minor, E minor, one bar each
chords={'F':(['F1','F2'],['A3','C4','E4','G4']),'G':(['G1','G2'],['B3','D4','E4','G4']),'A':(['A1','A2'],['G3','C4','E4','B4']),'E':(['E1','E2'],['G3','B3','D4','F#4']),'C':(['C2','C3'],['G3','C4','D4','E4'])}
hook={'F':((0,'C5'),(3,'E5'),(6,'G5'),(10,'E5'),(12,'A5'),(14,'G5')),'G':((0,'B4'),(3,'D5'),(6,'G5'),(10,'D5'),(12,'B5'),(14,'A5')),'A':((0,'C5'),(3,'E5'),(6,'A5'),(10,'G5'),(12,'E5'),(14,'D5')),'E':((0,'B4'),(3,'D5'),(6,'G5'),(10,'E5'),(12,'D5'),(14,'B4'))}
walk=((0,1,.20),(3,1,.12),(6,2,.10),(7,1,.12),(10,1,.20),(13,2,.08),(14,1,.14))
cards=(8,14,20,24,28,32);step=beat/4
def quiet(at):return any(c-1e-6<=at<c+.96 for c in cards)  # While a line of type is up, the band holds its breath.
def bassNote(at,f,d,g=1):
    y=tone(f,d+.05,14,.34,1.05,.003,0,.03);y=np.tanh(1.5*y)*.62;s=T(d+.05);y+=(np.sin(2*np.pi*f*s)*np.clip((d+.05-s)/.03,0,1)*np.minimum(1,s/.004))[:,None]*.55;bass.put(at,y,.46*g)
def pluck(at,f,g=1,pan=0,long=.30):
    y=tone(f,1.3,9,long,1.15,.0015,.0009,.2);y[:,0]*=1-.5*pan;y[:,1]*=1+.5*pan;keys.put(at,y,.15*g);room.put(at,y,.05*g);hall.put(at,y,.035*g)
    for i in range(1,4):keys.put(at+i*.375,y[:,::-1] if i%2 else y,.15*g*.30**i)                                    # dotted echoes, side to side
def stab(at,names,d=.16,g=1):
    for i,x in enumerate(names):y=tone(note(x),d+.12,16,d*1.15,.92,.002,.0042,.05);keys.put(at,y,.052*g,0);room.put(at,y,.030*g)
order='FGAE'
for b in range(4,18):
    c=order[(b-4)%4];roots,voices=chords[c];at=b*2
    pad.put(at,strings([note(x) for x in voices],2.35,.10,.40,1.75,8,b),.20)
    for s in range(16):
        q=at+s*step
        if quiet(q):continue
        if s in(0,7,10):K(q,1 if s!=7 else .72)
        if s in(4,12):S(q,1,b*20+s)
        if s%2==0:Hh(q,.95 if s%4==2 else .45,.05 if s%8==6 else .022,b*20+s)
        elif s in(3,11,15):Hh(q,.26,.014,b*20+s)
    for s,r,d in walk:
        if not quiet(at+s*step):bassNote(at+s*step,note(roots[r-1]),d)
    for s,x in hook[c]:
        if not quiet(at+s*step):pluck(at+s*step,note(x),1,.5*(-1)**s)
    for s in(2,5,11):
        if not quiet(at+s*step):stab(at+s*step,voices,.10,.75)
for i,c in enumerate(cards):
    roots,voices=chords[order[(int(c/2)-4)%4]];hit(c,.95);stab(c,voices+[voices[0][:-1]+'5'],.42,1.5);bassNote(c,note(roots[0]),.62,1.1);S(c+.5,.9,900+i);K(c+.75,.7);hall.put(c,strings([note(x) for x in voices],.9,.01,.5,1.3,10,70+i),.20)
    lead=swept(.62,lambda u:300*(26**u),lambda u:.9,lambda u:u**3.2,40+i);fx.put(c-.62,lead,.30);hall.put(c-.62,lead,.16)            # breath in before each line
# ---- Opening: one note, a pen, and light
def bell(at,f,g=1,d=2.6):
    t=T(d);y=sum(a*np.sin(2*np.pi*f*m*t+p)*np.exp(-t*k) for m,a,k,p in((1,1,1.5,0),(2.003,.42,2.6,.4),(3.01,.20,4.4,1),(4.17,.09,7,2),(6.2,.05,11,.7)))*np.minimum(1,t/.003);keys.put(at,y,.10*g,rng.uniform(-.35,.35));hall.put(at,y,.17*g)
pad.put(.15,strings([note(x) for x in('A2','E3','B3')],4.6,2.2,1.4,2.0,7,31),.26);pad.put(4.35,strings([note(x) for x in('F2','C3','A3','E4','G4')],3.5,.9,.35,1.55,11,32),.34)
for at,x,g in((.7,'E5',.8),(1.55,'B5',.55),(2.3,'A5',.6),(3.05,'G5',.55),(3.55,'E6',.7)):bell(at,note(x),g)
pen=swept(2.9,lambda u:2400+1500*np.sin(u*21),lambda u:.55,lambda u:min(1,u*9)*min(1,(1-u)*7)*(.55+.45*abs(np.sin(u*17))),77);fx.put(.7,pen,.085);hall.put(.7,pen,.05)
bloom=swept(1.3,lambda u:260*(9**u),lambda u:1.2,lambda u:np.sin(np.pi*u**.7)**2,78);fx.put(4.25,bloom,.16);hall.put(4.25,bloom,.10)
for at,x in((4.5,'C5'),(4.62,'E5'),(4.74,'G5'),(4.86,'B5'),(4.98,'E6')):bell(at,note(x),.45,2)
def pop(at,f=520,g=1):                                      # The island changing shape: a soft, round drop.
    t=T(.22);y=np.sin(2*np.pi*np.cumsum(f*(.55+.75*np.exp(-t*26)))/sr)*np.exp(-t*21)*np.minimum(1,t/.002);fx.put(at,y,.17*g);room.put(at,y,.09*g)
def tick(at,f=2100,g=1,pan=0):
    t=T(.06);y=(np.sin(2*np.pi*f*t)+.35*np.sin(2*np.pi*f*2.7*t))*np.exp(-t*95);fx.put(at,y,.085*g,pan);room.put(at,y,.04*g)
def chime(at,names,g=1,gap=.085):
    for i,x in enumerate(names):
        t=T(1.0);f=note(x);y=(np.sin(2*np.pi*f*t)+.25*np.sin(4*np.pi*f*t)*np.exp(-t*5))*np.exp(-t*5.2)*np.minimum(1,t/.004);fx.put(at+i*gap,y,.10*g,(-.3,.3)[i%2]);hall.put(at+i*gap,y,.07*g)
def whoosh(at,d=.5,g=1,up=True,seed=0):
    y=swept(d,(lambda u:380*(9**u)) if up else (lambda u:3200*(.09**u)),lambda u:.95,lambda u:np.sin(np.pi*min(1,u*1.02))**2.2,seed);fx.put(at,y,.24*g);hall.put(at,y,.08*g)
pop(5.75,430);bell(6.2,note('C5'),.6);bell(6.26,note('G5'),.5)
rise=swept(1.35,lambda u:240*(34**u),lambda u:.8,lambda u:u**2.6,90);fx.put(6.55,rise,.42);hall.put(6.55,rise,.10)
t=T(1.35);fx.put(6.55,np.sin(2*np.pi*np.cumsum(110*2**(2.2*(t/1.35)**1.6))/sr)*(t/1.35)**2.4*np.clip((1.35-t)/.02,0,1),.10)
# ---- An effect for everything that happens on screen
pop(8.95,360);tick(10.0,1500);tick(10.5,1900);chime(11.0,('G5','C6'),.7);whoosh(11.32,.36,.7,True,1);whoosh(12.6,.34,.6,False,2)
t=T(.80);u=t/.8;fx.put(12.9,np.sin(2*np.pi*np.cumsum(520*2**(1.15*u))/sr)*np.sin(np.pi*u)**1.2*.5,.055);[tick(12.9+i*.066,2300+i*70,.35,-.5+i*.09) for i in range(12)]
for at,x in((15.02,'E5'),(16,'G5'),(17,'A5'),(18,'B5'),(19,'D6')):bell(at,note(x),.62,1.8)
whoosh(17.75,.5,.8,True,3);[tick(21.02+i*.085,1050*1.09**i,.75,-.4+i*.13) for i in range(7)]
chime(22.0,('E5','B5'),1.0,.11);chime(23.0,('G5','D6','G6'),.9,.07);pop(24.95,340);pop(25.45,470,.9);whoosh(26.05,.36,.6,True,4);tick(26.4,1700,1);chime(27.2,('C6','E6','G6'),.95,.075);whoosh(27.12,.36,.5,False,5)
for i,at in enumerate((30.0,30.16,30.32)):
    w=swept(.55,lambda u:700*(5**u),lambda u:.8,lambda u:u**2.4,60+i);fx.put(at-.55,w,.17);t=T(.12);y=spectrum(rng.standard_normal(len(t)),band(250,3200,1))*np.exp(-t*58)+.7*np.sin(2*np.pi*(150+20*i)*t)*np.exp(-t*34);fx.put(at,y,.30,(-.5,0,.4)[i]);room.put(at,y,.12)
chime(30.42,('D5','A5'),.6);pop(31.35,560);whoosh(34.02,.36,.6,True,7);pop(34.25,400);tick(35.0,900,1.2);tick(35.06,620,1)
# ---- The quiet middle: a wide room, and the island crossing the screen
hit(36,.55,False);pad.put(36,strings([note(x) for x in('F2','C3','G3','A3','E4')],2.3,.25,.7,1.75,9,41),.32);pad.put(38,strings([note(x) for x in('G2','D3','G3','B3','D4')],2.05,.35,.25,1.55,11,42),.34)
for at,x in((36.25,'E5'),(36.75,'G5'),(37.25,'C6'),(37.75,'B5'),(38.25,'D6'),(38.75,'G5')):bell(at,note(x),.55,2.2)
whoosh(37.05,1.35,.75,False,8);pop(38.27,300,1.1);K(38.27,.5);whoosh(38.92,.55,1.0,False,9);K(39.02,.62);pop(39.42,250,1.1)
rise=swept(.95,lambda u:300*(30**u),lambda u:.8,lambda u:u**2.8,91);fx.put(38.98,rise,.40)
for i in range(8):drums.put(39.0+i*.125,snap(300+i),.10+.05*i*(i>2))
# ---- Everything at once, on every beat
for k in range(12):
    at=40+k*beat;c='FGA'[k//4];roots,voices=chords[c]
    if k==11:break
    hit(at,.17,False);K(at);S(at,.62 if k%2 else .34,500+k);stab(at,voices+[voices[1][:-1]+'5'],.20,1.15);bassNote(at,note(roots[0]),.20,1.05);bassNote(at+.25,note(roots[1]),.12,.9);bassNote(at+.375,note(roots[0]),.10,.8)
    for s in range(4):Hh(at+s*step,(.55,.3,1,.34)[s],(.02,.014,.075,.014)[s],600+k*4+s)
    for s,x in enumerate(('E5','G5','A5','C6') if c!='G' else ('D5','G5','B5','D6')):pluck(at+s*step,note(x),.62,(-1)**s*.6,.18)
    if k%4==0:pad.put(at,strings([note(x) for x in voices],2.1,.03,.2,1.35,12,80+k),.24)
    whoosh(at-.16,.22,.35,True,700+k)
for i in range(4):drums.put(45.5+i*.0625,snap(800+i),.22+.08*i)
suck=swept(.5,lambda u:5200*(.12**(1-u)),lambda u:.9,lambda u:u**3,95);fx.put(45.42,suck,.46)
# ---- One small island
hit(46,1.25);roots,voices=chords['C'];fin=[note(x) for x in('C2','G2','C3','G3','D4','E4','G4','C5')]
pad.put(46,strings(fin,7.6,.02,5.2,1.5,12,99),.50);hall.put(46,strings(fin,1.4,.01,1.0,1.1,14,98),.35);t=T(5);bass.put(46,(np.sin(2*np.pi*note('C2')*t)+.3*np.sin(4*np.pi*note('C2')*t)*np.exp(-t*2))*np.exp(-t*.85)*np.minimum(1,t/.004)*np.clip((5-t)/1.5,0,1),.34)
for i,x in enumerate(('G4','C5','E5','G5','C6')):bell(46.05+i*.17,note(x),.75,3)
for at,x,g in((47.5,'E6',.75),(48.35,'D6',.4),(48.95,'G5',.6),(49.2,'C6',.7),(50.6,'E5',.4),(51.4,'G6',.3)):bell(at,note(x),g,3)
# ---- Rooms, balance and level
def convolve(x,decay,length,pre,shape,seed):
    r=np.random.default_rng(seed);m=int(length*sr);t=np.arange(m)/sr;ir=r.standard_normal((m,2));ir=spectrum(ir,shape)*np.exp(-t/decay)[:,None]*np.minimum(1,t/.004)[:,None];dark=spectrum(ir,low(2600,1));mix=np.clip(t/(decay*1.6),0,1)[:,None];ir=ir*(1-mix)+dark*mix
    ir/=np.sqrt((ir**2).sum(0));size=1<<int(np.ceil(np.log2(len(x)+m)));y=np.fft.irfft(np.fft.rfft(x,size,axis=0)*np.fft.rfft(ir,size,axis=0),size,axis=0)[:len(x)];p=int(pre*sr);return np.concatenate([np.zeros((p,2)),y])[:len(x)]
duck=np.ones(len(drums.x));tt=np.arange(int(.5*sr))/sr
for at,g in kicks:
    i=int(at*sr);j=min(len(duck),i+len(tt));duck[i:j]=np.minimum(duck[i:j],1-.62*min(1,g)*np.exp(-tt[:j-i]/.105)*np.minimum(1,tt[:j-i]/.004+.2))
D=duck[:,None]
mix=drums.x+bass.x*(.35+.65*D)+keys.x*(.6+.4*D)+pad.x*(.15+.85*D)*.92+fx.x+convolve(room.x,.16,.7,.006,band(280,9000,1),11)*1.0+convolve(hall.x,.85,3.6,.022,band(220,7500,1),12)*(.35+.65*D)*1.05
gap=np.ones(len(mix));a,b=int(7.90*sr),int(8.0*sr);gap[a:b]=np.linspace(1,0,b-a)**2;a,b=int(45.93*sr),int(46*sr);gap[a:b]=np.linspace(1,0,b-a)**2 # a held breath before the two big moments
mix=spectrum(mix*gap[:,None],lambda f:high(30,3)(f)*(.40+.60*high(135,1.3)(f))*(1+1.15*high(1500,1)(f)+.75*high(6000,1)(f)))[:n]
def loudness(y): # Close to the broadcast measure: weighted, gated blocks.
    w=spectrum(y,lambda f:high(60,1)(f)*(1+.58*high(1700,1)(f)));m=int(.4*sr);e=np.array([(w[i:i+m]**2).mean(0).sum() for i in range(0,len(w)-m,m//4)]);l=-.691+10*np.log10(e+1e-12);e=e[l>-60];l=l[l>-60];r=-.691+10*np.log10(e.mean())-10;return -.691+10*np.log10(e[l>r].mean())
def limit(y,ceiling=.89):
    peak=np.abs(y).max(1);m=96;k=len(peak)//m+1;blocks=np.array([peak[i*m:(i+1)*m].max(initial=0) for i in range(k)]);need=np.minimum(1,ceiling/np.maximum(blocks,1e-9));ahead=np.array([need[i:i+3].min() for i in range(k)]);g=np.empty(k);c=1
    for i in range(k):c=min(ahead[i],c+(1-c)*.018);g[i]=c
    return y*np.interp(np.arange(len(y)),(np.arange(k)+.0)*m,g)[:,None]
level=10**((-14-loudness(mix))/20)
for _ in range(3): # Always from the clean mix, so nothing is squeezed twice.
    y=limit(np.tanh(mix*level*.55)/.55);level*=10**((-14-loudness(y))/20)
fade=np.clip((total-np.arange(n)/sr)/1.4,0,1);y*=fade[:,None]
peak=np.abs(y).max();print('loudness %.1f, peak %.2f'%(loudness(y),peak))
(np.clip(y,-1,1)*32767).astype('<i2').tofile(sys.argv[1])
if len(sys.argv)>2:
    for a,b in((10,14),(40,45.5)):
        z=np.abs(np.fft.rfft(y[int(a*sr):int(b*sr)],axis=0))**2;f=np.fft.rfftfreq(int(b*sr)-int(a*sr),1/sr);e=[z[(f>=u)&(f<v)].sum() for u,v in((0,60),(60,150),(150,500),(500,2000),(2000,6000),(6000,24000))];print('balance %g-%g s:'%(a,b),' '.join('%.0f%%'%(100*q/sum(e)) for q in e))
    from PIL import Image # A look at the sound: time across, pitch upward.
    m=y.mean(1);size=4096;hop=int(n/2160);f=np.fft.rfftfreq(size,1/sr);rows=np.geomspace(30,16000,420);img=np.zeros((420,2160));win=np.hanning(size)
    for i in range(2160):
        s=m[i*hop:i*hop+size];s=np.pad(s,(0,size-len(s)));img[::-1,i]=np.interp(rows,f,20*np.log10(np.abs(np.fft.rfft(s*win))/size*4+1e-7))
    Image.fromarray(np.uint8(np.clip((img+92)/72,0,1)*255)).save(sys.argv[2])
    for i in range(27):
        s=y[i*2*sr:(i+1)*2*sr];print('%2d %5.1f dB'%(i,10*np.log10((s**2).mean()+1e-12)),end='  ' if i%9<8 else '\n')
