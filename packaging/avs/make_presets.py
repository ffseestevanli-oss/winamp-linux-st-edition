#!/usr/bin/env python3
"""Makes the Steventechno presets for AVS.

Usage: make_presets.py <folder>

All of them were written for this edition and carry its license. To change one
or add one, edit PRESETS below and run the script again.
"""
import pathlib
import sys

from avsfile import *

PRESETS = {}


def add(name, *parts, clean=False):
    assert name not in PRESETS, name
    PRESETS[name] = preset(*parts, clean=clean)


# ---- Shared code ----

# t: time, k: kick that decays after a beat, and how loud the lows, the middle
# and the highs are (about 0 to 1).
TICK = """t=t+.02;k=k*.92;
lo=min(1,getspec(.01,.03,0)*2);mi=min(1,getspec(.12,.15,0)*4);hi=min(1,getspec(.55,.4,0)*8);
"""
KICK = "k=1;"
ASPECT = "a=h/w;"
FULL = TICK + ASPECT


def hue(at, light=".5", depth=".5"):
    """A color from the wheel; `at` in radians."""
    return (f"hu={at};red={light}+{depth}*cos(hu);green={light}+{depth}*cos(hu-2.094);"
            f"blue={light}+{depth}*cos(hu+2.094);")


def turn(ax, ay, az="0"):
    """Per frame: prepares SPIN for these angles."""
    return (f"sa=sin({ax});ca=cos({ax});sb=sin({ay});cb=cos({ay});sc=sin({az});cc=cos({az});")


# Turns the point px,py,pz and puts it on the screen with x,y; zz is its depth
# and q its size there.
SPIN = """x1=px*cb+pz*sb;z1=pz*cb-px*sb;y1=py*ca-z1*sa;zz=z1*ca+py*sa;x2=x1*cc-y1*sc;y2=y1*cc+x1*sc;
q=1.6/(zz+3);x=x2*q*a;y=y2*q;
"""


def ramp(steps=128, code="red=.5-.5*cos(i*6.2832);green=red;blue=red;", frame=""):
    """Fills the picture with upright stripes that warp() then bends."""
    return scope(f"x=i*2-1;s=1-s;y=if(s,1.02,-1.02);{code}", f"n={steps};s=0;linesize=w/n+1.5;" + frame)


def bands(count, code, frame=""):
    """Fills the picture with level stripes; u goes from 0 at the top to 1."""
    return scope(f"g=floor(i*(n-1)+.5);e=g%3;u=(floor(g/3)+.5)/{count};x=if(e<2,-1,1);skip=e<2;y=u*2-1;{code}",
                 f"n={count}*3;linesize=h/{count}+2;" + frame)


def spokes(count, code, frame=""):
    return scope(f"g=floor(i*(n-1)+.5);e=g%3;u=floor(g/3)/{count};{code}", f"n={count}*3;" + frame)


def trail(*sprites):
    """Sprites that add up among themselves but do not burn into their own trail."""
    return layer(mode(ADD), *sprites, clean=True, mix=L_MAX)


def calm(*parts, alpha=36):
    """Follows sound that would flicker, a little in every frame."""
    return layer(layer(*parts, clean=True, mix=L_ALPHA, alpha=alpha))


FIRE = palette(0x000000, 0x3A0008, 0xA81800, 0xFF6A00, 0xFFC840, 0xFFFFE0)
ICE = palette(0x000008, 0x001A48, 0x0060B0, 0x38C0F0, 0xC8F8FF, 0xFFFFFF)
SYNTH = palette(0x08001A, 0x3A0A5E, 0xB01A90, 0xFF4FA0, 0xFFA060, 0xFFF0B0)
ACID = palette(0x000400, 0x06300A, 0x1C8C10, 0x98E020, 0xF8FF60, 0xFFFFFF)
DEEP = palette(0x00040A, 0x02203A, 0x086070, 0x20B898, 0xA8F0C0, 0xFFFFF0)
VELVET = palette(0x060008, 0x2C0430, 0x7A0C4C, 0xD83858, 0xF8A080, 0xFFF4E0)
RAINBOW = palette(0x000000, 0x2010A0, 0x0090E0, 0x00C060, 0xF0E020, 0xFF6010, 0xF02080, 0xFFFFFF)
GOLD = palette(0x040200, 0x3A2004, 0x8C5A10, 0xD8A030, 0xFFE080, 0xFFFFF0)
MINT = palette(0x04080C, 0x103848, 0x209890, 0x80F0C0, 0xF8FFD8)
CANDY = palette(0x180828, 0x6A1C9A, 0xF03CB0, 0xFFA8D0, 0x80E8FF, 0xFFFFFF)
TOXIC = palette(0x000000, 0x102800, 0x40A000, 0xD0FF00, 0x600080, 0xFF40FF)
STEEL = palette(0x020406, 0x1A2630, 0x4A6478, 0x98B4C4, 0xF4FCFF)


# ---- Tunnels and vortices ----

add("Neon Drain",
    fade(3), warp("d=d*(.955-.03*k);r=r+.035+.05*sin(d*6-t);", FULL, KICK, polar=True, grid=(28, 22)),
    mode(ADD, 2),
    scope("r=i*6.2832+t;d=.2+k*.15+v*.2;x=cos(r)*d*a;y=sin(r)*d;" + hue("t*2+i*6.283"), "n=180;" + FULL, KICK))

add("Wormhole Express",
    ramp(96, "red=pow(.5-.5*cos(i*25.133),2);green=red;blue=red;"),
    warp("u=x-sin(t*.7)*.35;s=(y-cos(t*.5)*.3)*a;e=sqrt(u*u+s*s)+.02;x=.2/e+t*.6+(.18+k*.1)*cos(4*atan2(s,u)+log(e)*3+t);y=0;",
         FULL, KICK, grid=(64, 48), wrap=True),
    SYNTH,
    mode(SUB), glow("x=cx;y=cy;sizex=.45;", "n=2;" + FULL + "cx=sin(t*.7)*.35;cy=cos(t*.5)*.3;"),
    clean=True)

add("Event Horizon",
    layer(fade(2), warp("d=d*(.965-.03*k);r=r+.02/(d+.15);", FULL, KICK, polar=True, grid=(30, 24)),
          mode(MAX, 2),
          scope("r=i*6.2832;d=.25+abs(v)*.25+k*.05;x=cos(r)*d*a;y=sin(r)*d;red=1;green=.6+.4*sin(i*12.566+t*3);blue=red;",
                "n=160;" + FULL), blur(2)),
    FIRE,
    faces("r1=i*6.2832;r2=r1+.14;x1=0;y1=0;x2=cos(r1)*.235*a;y2=sin(r1)*.235;x3=cos(r2)*.235*a;y3=sin(r2)*.235;"
          "red1=0;green1=0;blue1=0;", "n=48;a=h/w;"))

add("Square Descent",
    fade(3), warp("x=(x*cr-y*sr)*z;y=(y*cr+x*sr)*z;", FULL + "z=.95-.04*k;cr=cos(.02*sin(t*.3));sr=sin(.02*sin(t*.3));", KICK),
    mode(REPLACE, 3),
    scope("g=floor(i*4+.01);x=.9*if(g==1,1,if(g==2,1,-1));y=.9*if(g<2,-1,1);y=if(g==4,-1,y);" + hue("t+k*2", ".55"),
          "n=5;" + FULL, KICK),
    scope("g=floor(i*4+.01);s=.18+lo*.3;x=s*a*if(g==1,1,if(g==2,1,-1));y=s*if(g<2,-1,1);y=if(g==4,-s,y);" + hue("t+3", ".6"),
          "n=5;" + FULL, KICK))

add("Spectral Tunnel",
    layer(warp("y=y+.022;", grid=(3, 60)), mode(REPLACE, 5),
          scope("x=i*2-1;y=.95;f=abs(i*2-1);red=min(1,.12+getspec(f*.45+.005,.02,0)*(4+f*20));green=red;blue=red;", "n=96;")),
    warp("e=sqrt(x*x+y*y*a*a)+.0001;u=atan2(y*a,x)/3.1416;y=.93-min(1.9,.32/e);x=abs(u)*2-1;", ASPECT, grid=(64, 48)),
    RAINBOW)

add("Corkscrew",
    layer(fade(2), warp("d=d*.975;r=r+.05*(1.2-d);", polar=True), mode(ADD, 2),
          scope("u=i*4-floor(i*4);r=floor(i*3.999)*1.5708+t*1.5+u*.5;d=.12+u*.35+v*.2;"
                "x=cos(r)*d*a;y=sin(r)*d;skip=u<.03;red=.8;green=.8;blue=.8;", "n=200;" + FULL)),
    CANDY)

add("Hyperspace Lanes",
    warp("d=d*(.93-.03*k);", FULL, KICK, polar=True, grid=(3, 3)), fade(4), mode(MAX),
    glow("j=floor(i*(n-1)+.5);r=j*2.3999+t*.2;"
         "f=j*.7548+t*.5;f=f-floor(f);d=.03+f*f*1.4;x=cos(r)*d*a;y=sin(r)*d;sizex=.05+f*.35;" + hue("r+t", ".6", ".4"),
         "n=70;" + FULL, KICK))

add("Cathedral Tunnel",
    layer(fade(2), warp("d=d*(.96+.012*cos(r*8));", polar=True, grid=(48, 36)), mode(MAX, 2),
          scope("r=i*6.2832;d=.25+.1*abs(sin(r*4+t))+v*.15;x=cos(r)*d*a;y=sin(r)*d;red=.6+.4*sin(r*4+t*2);green=red;blue=red;",
                "n=256;" + FULL)),
    GOLD, mirror(left=True, top=True))

add("Drainpipe Blues",
    layer(fade(1), warp("d=d*.965;r=r+.02*sin(t)+.03*sin(d*14-t*3);", FULL, polar=True, grid=(36, 28)), mode(MAX, 3),
          scope("r=i*6.2832;d=.16+k*.1+v*.25;x=cos(r)*d*a;y=sin(r)*d;red=.3+abs(v)*2;green=red;blue=red;", "n=120;" + FULL)),
    ICE)

add("Triangle Freefall",
    fade(2), warp("x=x*cr-y*sr;y=y*cr+x*sr;x=x*z;y=y*z;", FULL + "z=.955;cr=cos(.03);sr=sin(.03);", grid=(20, 16)),
    mode(ADD, 3),
    scope("r=floor(i*3+.01)*2.0944-1.5708+t*.3;d=.85+k*.15;x=cos(r)*d*a;y=sin(r)*d;" + hue("t*1.7", ".5"), "n=4;" + FULL, KICK),
    mode(MAX, 1), scope("x=(i-.5)*.5;y=v*.3;red=hi;green=mi;blue=1;", "n=60;" + FULL))

# ---- Plasmas ----

add("Lava Theatre",
    ramp(), warp("x=sin(x*2.1+t)+sin(y*1.7-t*.8)+.7*sin((x+y)*2.3+t*.6)+lo*.4;y=0;", FULL, grid=(48, 36), wrap=True), FIRE)

add("Oil on Water",
    ramp(), warp("u=x+.5*sin(y*2+t*.6);s=y+.5*cos(x*2.4-t*.5);x=1.5*sin(u*2.5+t*.4)*cos(s*2.2)+.6*sqrt(u*u+s*s)+t*.2;y=0;",
                 FULL, grid=(52, 40), wrap=True), RAINBOW, blur(2))

add("Molten Glass",
    ramp(), warp("u=x*1.4;s=y;u=u+.4*sin(s*3+t);s=s+.4*sin(u*3-t*1.1);u=u+.25*sin(s*5+t*1.3);x=u*s*2+t*.3+k*.2;y=0;", FULL, KICK,
                 grid=(56, 42), wrap=True), VELVET,
    bump("x=.5+.4*cos(q);y=.5+.4*sin(q);q=q+.02;", depth=35))

add("Magnetic Lines",
    ramp(160, "red=pow(.5+.5*cos(i*6.2832),3);green=red;blue=red;"),
    warp("u=x-px;s=(y-py)*a;e=x+px;f=(y+py)*a;x=log((u*u+s*s+.0004)/(e*e+f*f+.0004))*(1.1+k*.15)+t;y=0;",
         FULL + "px=.45*cos(t*.4);py=.45*sin(t*.5);", grid=(56, 42), wrap=True), ICE)

add("Interference Pond",
    ramp(), warp("e=sqrt(sqr(x-.5*cos(t))+sqr(y*a-.3*sin(t*1.2)));f=sqrt(sqr(x+.5*cos(t*.8))+sqr(y*a+.35*sin(t*.7)));"
                 "x=(sin(e*16-t*3)+sin(f*16-t*3))*(.35+lo*.3);y=0;", FULL, grid=(56, 42), wrap=True), DEEP)

add("Northern Lights",
    layer(calm(ramp(128, "red=.3+getspec(i*.4,.02,0)*(3+i*14);green=red;blue=red;")),
          warp("u=x+.35*sin(x*3+t*.7)+.2*sin(x*7-t*.5);y=0;x=u;alpha=1;", FULL, grid=(40, 10)),
          clean=True),
    DEEP,
    layer(clear(),
          bands(64, "f=y+.3;red=if(f<0,max(0,1+f*1.4),max(0,1-f*1.1));green=red;blue=red;"),
          warp("y=y+.18*sin(x*4+t)+.1*sin(x*9-t*1.4);", FULL, grid=(24, 16)), mix=L_MULTIPLY),
    mode(ADD), glow("j=floor(i*(n-1)+.5);x=sin(j*91.7)*1;y=sin(j*47.3)*.9;sizex=.05+.03*sin(t*3+j);red=.7;green=.8;blue=1;",
                    "n=60;" + FULL))

# ---- Rings and sound circles ----

add("Speaker Cone",
    calm(ramp(144, "red=(.42+.16*sin(i*44)+getosc(i*.6,.01,0)*4)*(i<.93);green=red;blue=red;")),
    warp("x=min(.98,sqrt(x*x+y*y*a*a)*1.7*(1-k*.12))-.99;y=0;", FULL, KICK, grid=(56, 42)), VELVET, clean=True)

add("Vinyl",
    ramp(160, "red=.12+.12*sin(i*400)+abs(getosc(i*.8,.01,0))*.9*(i<.9);green=red;blue=red;"),
    warp("e=sqrt(x*x+y*y*a*a);u=atan2(y*a,x);x=min(.99,e*1.9)*2-1;x=if(e>.52,.99,x);y=0;", FULL, grid=(56, 42)), STEEL,
    mode(ADD, 3),
    scope("g=floor(i*1.999);u=(i*2-g)*.5+g*3.1416+t;j=1-j;e=.2+.3*j;x=cos(u)*e*a;y=sin(u)*e;skip=(i*2-g)<.03;"
          "red=.09;green=.09;blue=.13;", "n=100;j=0;" + FULL),
    faces("r1=i*6.4;r2=r1+.2;e=.15+lo*.02;x1=0;y1=0;x2=cos(r1)*e*a;y2=sin(r1)*e;x3=cos(r2)*e*a;y3=sin(r2)*e;"
          "red1=.9;green1=.2+.2*sin(r1+t);blue1=.55;", "n=32;" + FULL), clean=True)


add("Ripple Clock",
    layer(fade(3), warp("d=d*(.97+.02*sin(d*20-t*4));", FULL, polar=True, grid=(36, 28)), mode(MAX, 2),
          spokes(12, "r=u*6.2832+t*.4;d=if(e<1,.1,.3+getspec(u*.5,.04,0)*2);x=cos(r)*d*a;y=sin(r)*d;skip=e>1;red=1;green=1;blue=1;", FULL),
          blur(2)), MINT)

add("Halo Choir",
    fade(6), warp("d=d*.99;", polar=True, grid=(3, 3)), mode(MAX, 1),
    *[scope(f"r=i*6.2832;d={.25 + .17 * j}+getosc(i*{.2 + .1 * j},.01,0)*{.12 + .04 * j}*sin(i*3.1416);x=cos(r+t*{(-1) ** j * .3})*d*a;y=sin(r+t*{(-1) ** j * .3})*d;"
            + hue(f"r+{j * 1.5}+t", ".6", ".4"), "n=200;" + FULL) for j in range(5)],
    blur(2))

add("Eclipse",
    layer(fade(4), warp("d=d*(.95-.02*k);", FULL, KICK, polar=True, grid=(3, 3)), mode(MAX, 2),
          spokes(90, "r=u*6.2832;d=if(e<1,.3,.32+getspec(abs(u*2-1)*.4,.02,0)*(1+abs(u*2-1)*3));x=cos(r)*d*a;y=sin(r)*d;skip=e>1;red=1;green=1;blue=1;", FULL)),
    FIRE,
    faces("r1=i*6.4;r2=r1+.2;x1=0;y1=0;x2=cos(r1)*.31*a;y2=sin(r1)*.31;x3=cos(r2)*.31*a;y3=sin(r2)*.31;red1=.02;green1=0;blue1=.03;", "n=32;a=h/w;"))

add("Breathing Mandala",
    layer(fade(1), warp("d=d*(.985+.02*sin(t));r=r+.01;", FULL, polar=True, grid=(24, 20)), mode(MAX, 1),
          scope("r=i*37.699;d=.45+.3*sin(r*8/6+t)*cos(t*.7)+v*.15;x=cos(r)*d*a;y=sin(r)*d;red=.5+.5*cos(r*4+t);green=red;blue=red;",
                "n=600;" + FULL)), CANDY, mirror(left=True, top=True))

add("Equalizer Bloom",
    fade(3), mode(MAX, 6),
    spokes(48, "f=getspec(abs(u*2-1)*.45,.02,0)*(1.6+abs(u*2-1)*6);r=u*6.2832+1.5708+sin(t*.3);d=if(e<1,.14,.2+f*.8);x=cos(r)*d*a;y=sin(r)*d;skip=e>1;"
           + hue("u*6.2832+t", ".55", ".45"), FULL),
    blur(2), warp("d=d*.975;", polar=True, grid=(3, 3)))

# ---- Scopes in the air ----

add("Silk Oscillograph",
    layer(fade(2), warp("y=y*.985+.006*sin(x*5+t*2);x=x*.995;", FULL, grid=(24, 18)), mode(MAX, 1),
          scope("x=i*2.1-1.05;y=v*.6*sin(i*3.1416)+.25*sin(i*5+t);red=.75;green=.75;blue=.75;", "n=300;" + FULL)), SYNTH)

add("Lissajous Lantern",
    fade(3), warp("d=d*.985;r=r+.01*sin(t*.5);", FULL, polar=True, grid=(20, 16)), mode(ADD, 1),
    scope("r=i*6.2832;x=sin(r*fx+t)*(.7+v*.15)*a;y=sin(r*fy+t*.7)*(.7+v*.15);" + hue("r*2+t", ".45", ".45"),
          "n=500;" + FULL, "k=1;c=c+1;fx=2+c%3;fy=3+c%4;", "fx=2;fy=3;"))

add("Phase Portrait",
    fade(4), blur(2), mode(ADD, 1),
    scope("g=getosc(i*.7,.004,1);f=getosc(i*.7+.05,.004,2);x=(g*cr-f*sr)*1.1*a;y=(g*sr+f*cr)*1.1;" + hue("i*3+t", ".5", ".5"),
          "n=360;linesize=2;cr=cos(t*.3);sr=sin(t*.3);" + FULL), mirror(left=True), mirror(top=True))

add("Fireline",
    layer(warp("y=y+.022;x=x+.006*sin(y*13+t*7)+.004*sin(y*31-t*9);", FULL, grid=(24, 30)), blur(1), fade(1), mode(MAX, 6),
          scope("x=i*2.1-1.05;y=.93-abs(v)*.15;red=.65+getosc(i,.02,0)*.6+.35*sin(i*40+t*9)*sin(i*17-t*5);green=red;blue=red;", "n=140;" + FULL)),
    FIRE)

add("Blue Gas Burner",
    layer(warp("y=y+.026*(1.3-abs(x));x=x*1.012;", FULL, grid=(20, 14)), fade(5), blur(2), mode(ADD, 4),
          spokes(26, "x=(u*2-1)*.8+.04;f=getspec(u*.5,.03,0)*(2+u*7);y=if(e<1,.9,.9-f*.6-.05);skip=e>1;red=.6;green=red;blue=red;", FULL)),
    palette(0x000004, 0x000A50, 0x0040D8, 0x20A0FF, 0xC0F0FF, 0xFFE0A0))

add("Lightning Rod",
    fade(9), warp("d=d*.99;", polar=True, grid=(3, 3)), mode(ADD, 2),
    *[scope(f"r=r+(rand(1000)/500-1)*.11;x=i*2.2-1.1;y=r*sin(i*3.1416)*{1 + j * .4}*(.5+lo+k);red=.45+k*.4;green=.5+k*.4;blue=1;",
            "n=44;r=0;" + FULL, KICK) for j in range(4)],
    blur(2), mirror(left=True))

add("Woven Sound",
    layer(fade(3), warp("x=x*.99;y=y*.99;", grid=(3, 3)), mode(MAX, 1),
          *[scope(f"x=i*2.1-1.05;y={-.75 + .3 * j}+getosc(i*.9,.01,{j % 3})*.3+.08*sin(i*9+t*{1 + j * .3});red=.35+.5*sin(i*3.1416);green=red;blue=red;",
                  "n=160;" + FULL) for j in range(6)],
          *[scope(f"y=i*2.1-1.05;x={-.75 + .3 * j}+getosc(i*.9,.01,{j % 3})*.2+.08*sin(i*9-t*{1 + j * .3});red=.35+.5*sin(i*3.1416);green=red;blue=red;",
                  "n=160;" + FULL) for j in range(6)]), DEEP)

add("Rope Dancer",
    fade(4), warp("y=y*.985;x=x+.002*sin(y*6+t);", FULL, grid=(12, 12)), mode(REPLACE, 4),
    scope("r=i*18.85+t*3;d=.12+.08*sin(i*6+t)+abs(v)*.2;x=i*2.2-1.1;y=.35*sin(i*4+t*1.3)+cos(r)*d;f=.55+.45*sin(r);"
          "red=f;green=f*.4;blue=.3+f*.6;skip=f<.15;", "n=300;" + FULL),
    scope("r=i*18.85+t*3+3.1416;d=.12+.08*sin(i*6+t)+abs(v)*.2;x=i*2.2-1.1;y=.35*sin(i*4+t*1.3)+cos(r)*d;f=.55+.45*sin(r);"
          "red=f*.2;green=f*.8;blue=f;skip=f<.15;", "n=300;" + FULL))

add("Signature",
    mode(MAX, 3),
    scope("f=j+i*1.1;x=.6*sin(f*2.3)+.3*sin(f*7.1+v*.4);y=.6*cos(f*3.1)+.3*cos(f*5.7+v*.4);" + hue("f*2", ".6", ".4"),
          "n=160;j=t*1.2;" + FULL), blur(2),
    warp("x=x+.0025*sin(y*7+t);y=y+.0025*cos(x*7+t);", FULL, grid=(24, 18)))

add("Heartbeat Monitor",
    layer(warp("x=x+.02;", grid=(60, 3)), scope("x=.955+i*.05;y=0;red=0;green=0;blue=0;y=i*2-1;x=.97;", "n=2;linesize=16;"),
          mode(REPLACE, 2),
          scope("x=.945+i*.021;y=if(i<.5,l,m);red=1;green=1;blue=1;", "n=2;linesize=3;l=m;m=-getosc(.5,.01,0)*.55-k*sin(k*14)*.7;" + FULL, KICK, "m=0;")),
    palette(0x001008, 0x003018, 0x009040, 0x30FF80, 0xE0FFE8), blur(2),
    layer(ramp(160, "red=if(sin(i*251)>0,1,.75);green=red;blue=red;"), mix=L_MULTIPLY))

# ---- Solids in space ----

add("Glass Cube",
    fade(5), warp("d=d*.98;r=r+.01;", polar=True, grid=(16, 12)), mode(ADD, 2),
    scope("j=floor(i*(n-1)+.5);e=floor(j/3);skip=(j%3)<1;g=if((j%3)>1,1,-1);f=e%4;c=if(f&1,1,-1);f=if(f&2,1,-1);"
          "px=if(e<4,g,c);py=if(e<4,c,if(e<8,g,f));pz=if(e<8,f,g);px=if(e>7,c,px);py=if(e>7,f,py);"
          "px=px*(.75+k*.25);py=py*(.75+k*.25);pz=pz*(.75+k*.25);" + SPIN + hue("zz+t", ".5", ".5"),
          "n=36;" + FULL + turn("t*.7", "t*.9"), KICK))

add("Sphere of Sound",
    fade(9), trail(glow(
        "u=i*2-1;r=i*n*2.39996;e=sqrt(1-u*u);f=.85+getspec(abs(u)*.5,.03,0)*(1+abs(u)*3);px=cos(r)*e*f;py=u*f;pz=sin(r)*e*f;" + SPIN
        + "sizex=.13*q;f=q*.9-.15;red=f*(.5+.5*sin(u*3+t));green=f*.5;blue=f;",
        "n=320;" + FULL + turn("t*.4", "t*.6"), KICK)), blur(2))

add("Donut Shop",
    layer(faces("j=floor(i*(n-1)+.5);g=j%2;e=floor(j/2);f=floor(e/12);e=e%12;"
          "u=f*.3142;s=e*.5236+t;u2=u+.3142;s2=s+.5236;"
          "d=1.05+.45*cos(s);px=cos(u)*d;pz=sin(u)*d;py=.45*sin(s);" + SPIN + "ax=x;ay=y;az=q;"
          "d=1.05+.45*cos(s2);px=cos(u2)*d;pz=sin(u2)*d;py=.45*sin(s2);" + SPIN + "bx=x;by=y;"
          "d=1.05+.45*cos(if(g,s2,s));c=if(g,u,u2);px=cos(c)*d;pz=sin(c)*d;py=.45*sin(if(g,s2,s));" + SPIN +
          "x1=ax;y1=ay;x2=bx;y2=by;x3=x;y3=y;z1=az;zbuf=1;f=(az-.36)*1.5+.1+.12*g;c=e%2;"
          "red1=f*(1.2+k);green1=f*if(c,.35,.8);blue1=f*if(c,.8,.35);",
          "n=480;zbclear=1;" + FULL + turn("t*.8", "t*.3", "t*.5"), KICK), clean=True),
    clean=True)

add("Pyramid Scheme",
    layer(fade(12), faces("j=floor(i*(n-1)+.5);c=j*1.5708;"
          "px=cos(c);pz=sin(c);py=.7;" + SPIN + "ax=x;ay=y;az=q;px=cos(c+1.5708);pz=sin(c+1.5708);" + SPIN + "bx=x;by=y;az=az+q;"
          "px=0;pz=0;py=-.8-k*.5;" + SPIN + "az=(az+q)/3;x1=ax;y1=ay;x2=bx;y2=by;x3=x;y3=y;z1=az;zbuf=1;" + hue("c+t", ".5", ".4") + "red1=red;green1=green;blue1=blue;",
          "n=4;zbclear=1;" + FULL + turn(".35*sin(t*.5)", "t"), KICK)),
    warp("x=x*2.2+t*.4;y=y*2.2+.2*sin(x+t);", FULL, grid=(3, 3), wrap=True), clean=True)

add("Skyline Flyover",
    clear(0x05020E), bands(64, "f=min(1,u*2);red=.05+f*f*.5;green=f*f*.12;blue=.12+f*.25;skip=skip+(u>.55);"),
    faces("j=floor(i*(n-1)+.5);g=j%2;p=floor(j/2)%2;e=floor(j/4);c=e%14;f=floor(e/14);z=10.6-f+fr;"
          "m=.4+getspec(abs(c-6.5)*.05+.01,.03,0)*(2+abs(c-6.5)*2)+1.1*abs(sin((f-fl)*7.3+c*3.1))*(abs(c-6.5)>1);"
          "wx=(c-6.5)*1.1;l=wx-.4;r=wx+.4;q=1/z;q2=1/(z+.7);b0=1.5*q+.05;b1=(1-m)*1.5*q+.05;b2=(1-m)*1.5*q2+.05;"
          "x1=l*if(p,q2,q);y1=if(p,b2,b1);x2=r*q;y2=if(p,b1,b0);x3=if(g,r*if(p,q2,q),l*q);y3=if(g,y1,y2);"
          "z1=q;zbuf=1;u=min(1,(11.5-z)/7)*if(p,1.3,.75);red1=u*(.35+.3*sin(c+t));green1=u*.18;blue1=u*.65;",
          "n=560;zbclear=1;" + FULL + "fr=1-(t*2-floor(t*2));fl=floor(t*2);"))

add("Atom Smasher",
    fade(5), mode(ADD, 1),
    *[scope(f"r=i*6.2832;px=cos(r)*1.15;pz=sin(r)*1.15;py=v*.2;" + SPIN + f"red={c[0]}*q;green={c[1]}*q;blue={c[2]}*q;",
            "n=90;" + FULL + turn(f"{j * 1.047}+t*.2", "t*.5", f"{j * 1.047}"))
      for j, c in enumerate([(1, .3, .5), (.3, 1, .6), (.3, .5, 1)])],
    glow("j=floor(i*(n-1)+.5);r=t*(4+j)+j*2;px=cos(r)*1.15;pz=sin(r)*1.15;py=0;sa=sin(j*1.047+t*.2);ca=cos(j*1.047+t*.2);sc=sin(j*1.047);cc=cos(j*1.047);"
         + SPIN + "sizex=.16*q;red=.8;green=.8;blue=.9;", "n=3;" + FULL + turn("t*.2", "t*.5")),
    trail(glow("r=i*40;f=.12+k*.2;x=cos(r)*f*i*a;y=sin(r)*f*i;sizex=.3+k*.4;red=.35;green=.2;blue=.08;", "n=8;" + FULL, KICK)), blur(2))

add("Double Helix",
    fade(8), mode(ADD, 1),
    spokes(36, "r=u*9+t*1.4+if(e<1,0,3.1416);px=cos(r)*.6;pz=sin(r)*.6;py=u*3.4-1.7;skip=e>1;" + SPIN + hue("u*6+t", ".28", ".28"),
           FULL + turn("0", "0", ".5+.2*sin(t*.3)")),
    trail(glow("j=floor(i*(n-1)+.5);u=floor(j/2)/36;r=u*9+t*1.4+(j%2)*3.1416;px=cos(r)*.6;pz=sin(r)*.6;py=u*3.4-1.7;" + SPIN
         + "sizex=.24*q*(1+getspec(u*.5,.03,0)*2);f=q-.1;red=f*if(j%2,.8,.1);green=f*.3;blue=f*if(j%2,.2,.8);",
         "n=72;" + FULL + turn("0", "0", ".5+.2*sin(t*.3)"))))


add("Stained Icosphere",
    layer(faces("j=floor(i*(n-1)+.5);g=j%2;e=floor(j/2);f=floor(e/16);e=e%16;"
          "u=f*.3927;u2=u+.3927;s=e*.3927;s2=s+.3927;px=sin(u)*cos(s);pz=sin(u)*sin(s);py=cos(u);" + SPIN + "ax=x;ay=y;az=q;"
          "px=sin(u2)*cos(s2);pz=sin(u2)*sin(s2);py=cos(u2);" + SPIN + "bx=x;by=y;c=if(g,u,u2);l=if(g,s2,s);"
          "px=sin(c)*cos(l);pz=sin(c)*sin(l);py=cos(c);" + SPIN
          + "x1=ax*m;y1=ay*m;x2=bx*m;y2=by*m;x3=x*m;y3=y*m;z1=az;zbuf=1;l=max(0,(q-.5)*3)*(.75+.35*g);"
          "c=getspec(f*.06+.01,.03,0)*(2+f);" + hue("e*.7+f*1.9+t", ".5", ".5") + "red1=red*l+c*l*.3;green1=green*l+c*l*.3;blue1=blue*l+c*l*.3;",
          "n=256;zbclear=1;m=1.45;" + FULL + turn("t*.5", "t*.7"), KICK), clean=True), clean=True)

add("Paper Planes",
    layer(fade(9), warp("x=x*.99;y=y*.99;", grid=(3, 3)),
          faces("j=floor(i*(n-1)+.5);g=j%2;e=floor(j/2);c=e*1.7;f=t*.5+c;cx=1.3*sin(f*.9+c);cy=.8*cos(f*.7+c*2);cz=1.2*sin(f+c*3);"
                "sb=sin(f*2);cb=cos(f*2);sa=sin(f*1.3);ca=cos(f*1.3);sc=0;cc=1;"
                "px=0;py=0;pz=.55;" + SPIN + "ax=x;ay=y;az=q;px=if(g,.3,-.3);py=-.06;pz=-.35;" + SPIN + "bx=x;by=y;px=0;py=.08;pz=-.3;" + SPIN
                + "l=1.6/(cz+3);x1=ax+cx*l*a;y1=ay+cy*l;x2=bx+cx*l*a;y2=by+cy*l;x3=x+cx*l*a;y3=y+cy*l;z1=az+l;zbuf=1;" + hue("c+t", ".6", ".35")
                + "l=if(g,1.2,.7)*(l+k*.4);red1=red*l;green1=green*l;blue1=blue*l;",
                "n=28;zbclear=1;" + FULL, KICK)))

add("Voxel Dance Floor",
    clear(0x06030C),
    faces("j=floor(i*(n-1)+.5);g=j%2;p=floor(j/2)%2;e=floor(j/4);c=e%12;f=11-floor(e/12);wx=(c-5.5)*.3;z=f*.3+1.2;"
          "m=.45+.22*sin(c*.7+t*2)*cos(f*.6-t)+getspec(.01+f*.03,.04,0)*(2+f*.7)*abs(getosc(.02+c*.075,.02,0))*3+k*.1*((c+f)%2);"
          "l=wx-.135;r=wx+.135;q=1.3/z;q2=1.3/(z+.27);b0=1.6*q-.45;b1=(1.1-m)*q-.45;b2=(1.1-m)*q2-.45;"
          "x1=l*if(p,q2,q);y1=if(p,b2,b1);x2=r*q;y2=if(p,b1,b0);x3=if(g,r*if(p,q2,q),l*q);y3=if(g,y1,y2);z1=q;zbuf=1;"
          + hue("m*7+t+c*.2", ".5", ".5") + "l=if(p,1.1,.45)*min(1,q*1.5);red1=red*l;green1=green*l;blue1=blue*l;",
          "n=576;zbclear=1;" + FULL, KICK))

add("Orbital Debris",
    fade(6), trail(glow(
        "j=floor(i*(n-1)+.5);f=sin(j*127.1)*43758.5;f=f-floor(f);r=j*2.4+t*(.35+.5*f);d=.95+f*.55;px=cos(r)*d;pz=sin(r)*d;py=.12*sin(j*7.7);"
        + SPIN + "f=(q-.2)*(.8+k*.5);sizex=.10*q*q*(1+f);red=f*.9;green=f*.6;blue=f*(.4+.3*sin(j));",
        "n=420;" + FULL + turn(".45+.2*sin(t*.23)", "0", ".35*sin(t*.17)"), KICK),
    glow("sizex=(.55+lo*.4)*(.4+i);x=0;y=0;red=.4+i*.3;green=.15+i*.2;blue=.45;", "n=2;" + FULL)))

add("Mobius Band",
    layer(fade(6), faces("j=floor(i*(n-1)+.5);g=j%2;e=floor(j/2);u=e*.08976;s=u*.5+t*.6;c=.4+lo*.15;d=1.05+c*cos(s);px=cos(u)*d;pz=sin(u)*d;py=c*sin(s);" + SPIN
          + "ax=x;ay=y;az=q;u2=u+.08976;s=u2*.5+t*.6;d=1.05-c*cos(s);px=cos(u2)*d;pz=sin(u2)*d;py=0-c*sin(s);" + SPIN + "bx=x;by=y;"
          "f=if(g,u,u2);s=f*.5+t*.6;l=if(g,-1,1);d=1.05+l*c*cos(s);px=cos(f)*d;pz=sin(f)*d;py=l*c*sin(s);" + SPIN
          + "x1=ax;y1=ay;x2=bx;y2=by;x3=x;y3=y;z1=az;zbuf=1;l=(az-.3)*2;" + hue("u*2+t*2", ".5", ".5")
          + "red1=red*l;green1=green*l;blue1=blue*l;", "n=140;zbclear=1;" + FULL + turn(".9+.3*sin(t*.4)", "t*.5"), KICK)))

add("Terrain Radio",
    layer(warp("y=y-.03;", grid=(3, 60)), mode(REPLACE, 6),
          scope("x=i*2-1;y=-.95;f=abs(i*2-1);red=min(1,.15+getspec(.01+f*.4,.02,0)*(4+f*18));green=red;blue=red;", "n=72;"), save(1), mix=L_IGNORE),
    layer(restore(1), warp("z=.22/(max(.02,y+.12));x=x*z*1.3;y=z*1.6-1.2;", FULL, grid=(20, 40)),
          tint("red=red*1.4;green=green*1.4;blue=blue*1.4;"), SYNTH),
    layer(clear(),
          bands(64, "f=y+.12;red=if(f<0,0,min(1,f*3));green=red;blue=red;"), mix=L_MULTIPLY),
    mode(ADD), glow("x=0;y=-.38;sizex=.95+k*.15-i*.4;red=.75;green=.25+i*.3;blue=.35;", "n=2;" + FULL, KICK))

add("Chrome Bubble",
    layer(ramp(), warp("u=x;s=y*a;e=min(.999,sqrt(u*u+s*s)*2);f=if(e<.99,1/sqrt(1-e*e*.92),.45);x=sin(u*f*3+t)+sin(s*f*4-t*.7)+.5*sin((u-s)*f*5+t*.4)+k*.2;y=0;",
                       FULL, KICK, grid=(60, 45), wrap=True)),
    STEEL, mode(ADD), glow("x=-.17*a;y=-.2;sizex=.35;red=.5;green=.5;blue=.55;", "n=1;" + ASPECT),
    scope("r=i*6.2832;x=cos(r)*.495;y=sin(r)*.495/a;red=.3;green=.4;blue=.5;", "n=90;linesize=2;" + ASPECT))

add("Wire Terrain",
    fade(24), mode(ADD, 1),
    scope("j=floor(i*(n-1)+.5);c=j%32;f=floor(j/32);u=c/31;z=.55+f*.17-fr*.17;px=(u-.5)*3.4;"
          "l=getspec(.01+abs(u-.5)*.6,.03,0)*(1+abs(u-.5)*8)*(.3+f*.09)+.09*sin(c*.9+(f+fl)*1.7)*cos((f+fl)*.6);"
          "x=px/z*.55;y=(.42-l)/z*.8-.12;skip=c<1;f=1-f/15;red=f*.95;green=f*(.15+l*1.5);blue=f*.75;",
          "n=480;fr=t*3-floor(t*3);fl=floor(t*3);" + FULL),
    scope("j=floor(i*(n-1)+.5);f=j%15;c=floor(j/15)*2;u=c/31;z=.55+f*.17-fr*.17;px=(u-.5)*3.4;"
          "l=getspec(.01+abs(u-.5)*.6,.03,0)*(1+abs(u-.5)*8)*(.3+f*.09)+.09*sin(c*.9+(f+fl)*1.7)*cos((f+fl)*.6);"
          "x=px/z*.55;y=(.42-l)/z*.8-.12;skip=f<1;f=1-f/15;red=f*.2;green=f*.5;blue=f*.9;",
          "n=240;fr=t*3-floor(t*3);fl=floor(t*3);" + FULL),
    blur(2))

# ---- Kaleidoscopes ----

def kaleido(count, spin="t*.2", zoom="1"):
    """Folds one wedge of the picture around the middle."""
    return warp(f"r=abs(((r+{spin})/6.2832*{count}+99)-floor((r+{spin})/6.2832*{count}+99)-.5)*6.2832/{count}+{spin}*.5;d=d*{zoom};",
                FULL, KICK, polar=True, grid=(64, 48), wrap=True)

add("Six Petal Glass",
    layer(ramp(), warp("x=sin(x*3+t)+cos(y*4-t*.7)+.5*sin(x*y*6+t);y=0;", FULL, grid=(44, 32), wrap=True), RAINBOW, kaleido(6)))

add("Rose Window",
    layer(fade(2), warp("x=x*.985;y=y*.985;", grid=(3, 3)), mode(ADD, 3),
          *[scope(f"r=i*6.2832;x=cos(r)*(.3+v*.2)+.4*sin(t*.7+{j * 2});y=sin(r)*(.3+v*.2)+.4*cos(t*.5+{j * 2});" + hue(f"t+{j * 2}", ".4", ".4"),
                  "n=80;" + FULL) for j in range(3)]),
    kaleido(8, "t*.1"))

add("Snowflake Engine",
    layer(fade(3), warp("d=d*.985;", polar=True, grid=(3, 3)), mode(MAX, 2),
          scope("y=0-i*.95;x=(v*.3*(1-i)+.06+.05*sin(i*14+t*2))*a;red=1;green=1;blue=1;", "n=90;" + FULL),
          scope("y=-.45-.25*sin(t)-i*.2;x=(i*.3+v*.1)*a;red=.8;green=.8;blue=.8;", "n=40;" + FULL)),
    warp("r=abs((r/6.2832*6+99.5)-floor(r/6.2832*6+99.5)-.5)*1.0472;", polar=True, grid=(56, 42)), ICE)

add("Mirror Maze",
    layer(ramp(128, "red=if(sin(i*50.265)>0,.85,.15);green=red;blue=red;"),
          warp("u=x*cr-y*sr;s=x*sr+y*cr;u=abs(u-.3);s=abs(s-.2);x=abs(u*cr+s*sr-.25)*2+t*.1;x=x+.15*sin(s*9+t);y=0;",
               FULL + "cr=cos(t*.25);sr=sin(t*.25);", grid=(56, 42), wrap=True)), CANDY, mirror(left=True), mirror(bottom=True))

add("Turkish Tile",
    layer(fade(4), mode(MAX, 2),
          scope("r=i*6.2832;d=.55+.25*cos(r*4+t)+v*.25;x=cos(r+t*.3)*d;y=sin(r+t*.3)*d;" + hue("r*2+t", ".55", ".45"), "n=200;" + FULL),
          scope("r=i*6.2832;d=.9+.1*sin(r*8-t*2);x=cos(r)*d;y=sin(r)*d;red=.1;green=.4;blue=.6;", "n=120;" + FULL)),
    warp("x=x*z*2;y=y*z*2*a;u=x;x=x*cr-y*sr;y=u*sr+y*cr;", FULL + "z=.8+.3*sin(t*.4);cr=cos(t*.1);sr=sin(t*.1);", grid=(3, 3), wrap=True))

add("Crystal Ballroom",
    layer(fade(6), mode(ADD), glow("j=floor(i*(n-1)+.5);x=sin(j*3.1+t*(.5+j*.03));y=cos(j*4.7+t*(.4+j*.04));sizex=.25+.3*getspec(j*.01,.03,0)*4+k*.1;" + hue("j+t", ".25", ".25"),
                                   "n=40;" + FULL, KICK)),
    kaleido(10, "t*.15"), mode(ADD, 1),
    scope("r=i*6.2832;d=.12+abs(v)*.3;x=cos(r)*d*a;y=sin(r)*d;red=.8;green=.8;blue=1;", "n=100;" + FULL))

add("Fractal Mirror",
    layer(warp("u=x*cr-y*a*sr;s=x*sr+y*a*cr;u=abs(u)*1.45-.45;s=(abs(s)*1.45-.3)/a;x=u;y=s;",
               FULL + "cr=cos(t*.23);sr=sin(t*.23);", grid=(56, 42)), fade(5), mode(ADD, 2),
          scope("r=i*6.2832;d=.3+v*.3+k*.2;x=cos(r)*d*a;y=sin(r)*d;" + hue("r+t*2", ".55", ".45"), "n=100;" + FULL, KICK)))

add("Sierpinski Echo",
    layer(warp("s=y*2;u=x*2;f=s>0;u=if(f,if(u>0,u-1,u+1),u);x=u;y=if(f,s-1,s+1);", grid=(64, 48)), fade(1),
          mode(MAX, 4),
          scope("r=floor(i*3+.01)*2.0944-1.5708;x=cos(r)*.95;y=sin(r)*.95+.2+v*.1;" + hue("t+i*4", ".6", ".4"), "n=4;" + FULL),
          scope("r=i*6.28;x=cos(r)*(.3+v*.4)*a;y=sin(r)*(.3+v*.4);" + hue("t*2+r", ".5", ".5"), "n=80;" + FULL)))

add("Julia Drift",
    layer(warp("u=x*1.25/a*a;s=y*1.1*a/a;f=u*u-s*s+cx;s=2*u*s+cy;x=f*.85;y=s*.85;",
               FULL + "cx=-.62+.18*sin(t*.31)-k*.05;cy=.38*cos(t*.23);", KICK, grid=(64, 48)), fade(4), mode(MAX, 3),
          scope("r=i*6.2832;x=cos(r)*(.93+v*.2);y=sin(r)*(.93+v*.2);red=1;green=1;blue=1;", "n=120;" + FULL),
          glow("x=cos(t)*.5;y=sin(t*1.3)*.5;sizex=.6;red=.9;green=.9;blue=.9;", "n=1;" + FULL)), RAINBOW)

# ---- Particles ----

add("Firefly Meadow",
    fade(5), mode(MAX), glow(
        "j=floor(i*(n-1)+.5);x=.95*sin(j*12.9+t*.13*(1+j%3)+.4*sin(t*.5+j));y=.2+.75*sin(j*78.2+t*.11*(1+j%4));f=pow(.5+.5*sin(t*(1+j%5)*.6+j),3)*(.6+hi+k*.5);"
        "sizex=.10+f*.09;red=f*.85;green=f;blue=f*.25;", "n=110;" + FULL, KICK),
    layer(clear(),
          scope("e=j%2;u=floor(j/2)/90;x=u*2-1+if(e,.03*sin(t+u*40)+.02*lo,0);y=if(e,.98-.35*abs(sin(u*317))-.1*sin(u*5+1),1.02);skip=e<1;j=j+1;red=.04;green=.22;blue=.10;",
                "n=180;j=0;linesize=3;" + FULL), mix=L_MAX, clean=True))

add("Star Fountain",
    fade(5), blur(2), trail(glow(
        "j=floor(i*(n-1)+.5);f=j*.6180+t*.6;f=f-floor(f);c=sin(j*91.3);l=.7+.3*sin(j*37.1);x=c*f*1.6*a;y=.95-l*f*4.4*(1-f*.95)*(.8+lo*.6);"
        "e=1-f;sizex=.09*e+.03;red=e*.7;green=e*(.35+.3*c);blue=.12+f*.6;", "n=220;" + FULL, KICK)))

add("Galaxy Merger",
    fade(9), trail(glow(
        "j=floor(i*(n-1)+.5);g=j%2;u=floor(j/2)*2/n;r=u*9+t*(1.2-u)+(j%4)*1.57;d=.05+u*.6;c=sin(j*53.7)*.08;"
        "px=cos(r)*d+c;py=sin(r)*d*if(g,.45,.85)+c*sin(j);x=(px+if(g,mx,-mx))*a*1.2;y=py+if(g,my,-my);sizex=.05+.05*(1-u);f=.5-u*.3+k*.2;"
        "red=f*if(g,.9,.35);green=f*.5;blue=f*if(g,.4,1);", "n=520;" + FULL + "mx=.55*cos(t*.3);my=.35*sin(t*.3);", KICK)))

add("Bubble Lamp",
    layer(mode(ADD), glow("j=floor(i*(n-1)+.5);f=j*.37+t*.06*(1+j%3);f=f-floor(f);x=.8*sin(j*2.7+.5*sin(t*.4+j));y=1.4-f*2.8;sizex=1.0+.5*sin(j*5)+lo*.3;red=.62;green=.62;blue=.62;",
                          "n=16;" + FULL),
          tint("red=min(1,max(0,(red-.48)*9))*(.35+red*.65);green=red;blue=red;", moving=False), blur(2), clean=True),
    palette(0x1C0430, 0x5A0A48, 0xE02850, 0xFF7830, 0xFFD070, 0xFFF4C0))

add("Swarm",
    fade(7), mode(ADD, 2), scope(
        "j=floor(i*(n-1)+.5);e=j%3;c=floor(j/3);f=t*1.1+c*.13;f=if(e>1,f+.07,f);px=.7*sin(f)+.35*sin(f*2.3+c*.31);py=.55*cos(f*1.3)+.3*sin(f*1.9+c*.17);"
        "x=px+.12*sin(c*7.1+f*3);y=py+.12*cos(c*5.3+f*3);skip=e<2;" + hue("c*.03+t", ".5", ".45"), "n=390;linesize=3;" + FULL), blur(2))

add("Confetti Cannon",
    layer(fade(14), faces(
        "j=floor(i*(n-1)+.5);c=sin(j*12.9898)*43758.5;c=c-floor(c);f=sin(j*78.233)*12543.1;f=f-floor(f);r=-1.5708+(c-.5)*1.9;d=(.5+f*1.3)*(1-exp(-age*2.6));"
        "cx=cos(r)*d*a*1.1;cy=.85+sin(r)*d*1.25+age*age*.38;u=age*(5+c*9)+j;s=.045;x1=cx+cos(u)*s*a;y1=cy+sin(u)*s*sin(age*7+j);x2=cx+cos(u+2)*s*a;y2=cy+sin(u+2)*s;x3=cx+cos(u+4)*s*a;y3=cy+sin(u+4)*s;"
        + hue("j*1.3", ".55", ".45") + "red1=red;green1=green;blue1=blue;", "n=190;age=if(age>1.6,0,age+.022);" + FULL, "age=if(age>1.1,0,age);", "age=1;")))


# ---- Patterns ----

add("Honeycomb Pulse",
    clear(0x08040E), faces("j=floor(i*(n-1)+.5);e=j%6;c=floor(j/6);f=floor(c/13);c=c%13;cx=(c-6+(f%2)*.5)*.19;cy=(f-4)*.29;d=sqrt(cx*cx+cy*cy*a*a);"
                    "l=getspec(.01+d*.3,.03,0)*(2+d*14)+.4+.25*sin(d*9-t*3)+k*.15;l=min(1,l);r=e*1.0472+.5236;s=.105*(.35+.65*l);"
                    "x1=cx;y1=cy;x2=cx+cos(r)*s;y2=cy+sin(r)*s/a;x3=cx+cos(r+1.0472)*s;y3=cy+sin(r+1.0472)*s/a;" + hue("d*3-t", ".5", ".5")
                    + "l=(.25+l*.9)*(.75+.25*sin(e*1.0472+1));red1=red*l;green1=green*l;blue1=blue*l;", "n=702;" + FULL, KICK))

RINGS = "red=if(sin(i*188.5)>0,1,0);green=red;blue=red;"
add("Moire Discs",
    layer(ramp(240, RINGS), warp("x=sqrt(sqr(x-.4*cos(t*.10))+sqr(y*a-.3*sin(t*.13)))*1.1-1;y=0;", FULL, grid=(56, 42))),
    layer(ramp(240, RINGS), warp("x=sqrt(sqr(x+.4*cos(t*.08))+sqr(y*a+.3*sin(t*.11)))*1.1-1;y=0;", FULL, grid=(56, 42)), mix=L_XOR),
    blur(2), GOLD)

CHECK = "red=if(sin(i*75.4)>0,1,0);green=red;blue=red;"
add("Op Art Weave",
    layer(ramp(192, CHECK), warp("f=1-.5*exp(-(sqr(x-px)+sqr(y*a-py))*7)*(1+k*.4);x=(x-px)*f+px;y=0;",
                                 FULL + "px=.5*sin(t*.7);py=.3*cos(t*.9);", KICK, grid=(64, 48))),
    layer(ramp(192, CHECK), warp("f=1-.5*exp(-(sqr(x-px)+sqr(y*a-py))*7)*(1+k*.4);x=((y*a-py)*f+py);y=0;",
                                 FULL + "px=.5*sin(t*.7);py=.3*cos(t*.9);", KICK, grid=(64, 48)), mix=L_XOR),
    palette(0x101014, 0xF4F0E4), blur(2))

add("Halftone Press",
    layer(mode(ADD), glow("j=floor(i*(n-1)+.5);c=j%32;f=floor(j/32);x=(c-15.5)/16+(f%2)/32;y=(f-9.5)/10;l=sin(x*3+t)+sin(y*4-t*.8)+sin((x+y)*3+t*.5);"
                          "sizex=max(.02,.13+.05*l+k*.02+lo*.02);red=1;green=1;blue=1;", "n=640;" + FULL, KICK),
          tint("red=min(1,max(0,(red-.35)*8));green=red;blue=red;", moving=False), clean=True),
    palette(0xF2E8D0, 0xE8305A, 0x20184A))

add("Pixel Disco",
    ramp(), warp("x=sin(x*3+t*1.3)+cos(y*4-t)+sin(sqrt(x*x+y*y)*5-t*2)+k*.5;y=0;", FULL, KICK, grid=(40, 30), wrap=True), RAINBOW,
    mosaic(20, 12, 12),
    layer(clear(0x505050), mode(ADD), glow("r=t*(.5+i*.3)+i*7;x=.7*sin(r);y=.6*cos(r*1.3);sizex=1.3+lo*.4;red=.8;green=.8;blue=.8;", "n=4;" + FULL), mix=L_MULTIPLY))

add("Bar Room",
    clear(0x05030C),
    faces("j=floor(i*(n-1)+.5);g=j%2;p=floor(j/2)%2;c=floor(j/4);u=c/31;f=min(1.6,getspec(.004+u*u*.6,.012+u*.04,0)*(1.6+u*14));"
          "if((j%4)==0,megabuf(c)=max(megabuf(c)*.9,f),0);if((j%4)==0,megabuf(c+64)=max(megabuf(c+64)-.008,megabuf(c)),0);"
          "l=u*1.88-.965;r=l+.045;d=if(p,.83-megabuf(c+64),.85-megabuf(c));bt=if(p,d+.015,.85);"
          "x1=l;y1=d;x2=r;y2=bt;x3=if(g,r,l);y3=if(g,d,bt);" + hue("u*4.5+t*.4", ".6", ".4") + "f=if(p,1.2,.8);red1=red*f;green1=green*f;blue1=blue*f;",
          "n=128;" + FULL),
    layer(clear(0xFFFFFF), scope("j=floor(i*(n-1)+.5);e=j%3;y=floor(j/3)/26*2-1;x=if(e<2,-1,1);skip=e<2;red=.25;green=.25;blue=.25;", "n=81;linesize=h/130;"),
          mix=L_MULTIPLY))

add("Harbor Lights",
    layer(mode(MAX), spokes(40, "f=min(.95,getspec(.005+abs(u-.5)*.7,.03,0)*(3+abs(u-.5)*24));x=(u*2-1)*.97;y=if(e<1,0,-f*.9-.04);skip=e>1;" + hue("u*5+t*.3", ".55", ".45"),
                            FULL + "linesize=w/60;"),
          glow("j=floor(i*(n-1)+.5);x=sin(j*51.3);y=-.95+.8*abs(sin(j*17.7));sizex=.06;red=.4+.3*sin(t*2+j);green=red;blue=red*1.2;", "n=50;" + FULL),
          glow("x=.6;y=-.65;sizex=.3;red=1;green=1;blue=.85;", "n=2;"), clean=True),
    warp("f=y>0;x=x+if(f,.03*sin(y*40+t*4)*(.3+y)+.02*sin(y*17-t*2),0);y=if(f,-y*1.05,y);", FULL, grid=(24, 80)),
    layer(clear(0xFFFFFF), bands(64, "red=.45-.3*u;green=red+.05;blue=red+.15;skip=skip+(u<.5);"), mix=L_MULTIPLY))

add("Sunset Boulevard",
    clear(0x12021F),
    bands(64, "red=.08+u*.65;green=u*u*.22;blue=.20+u*.18;"),
    spokes(48, "d=.6+k*.05;f=u*2-1;l=sqrt(1-f*f)*d*a;x=if(e<1,-l,l);y=-.22+f*d;skip=(e!=1)+(f>-.2)*(sin(f*30)>.75-f*.8);red=1;green=.95-u*.75;blue=.25+u*.4;",
           FULL + "linesize=h/70;", ),
    faces("x1=-1;y1=.05;x2=1;y2=1;x3=if(i>.5,1,-1);y3=if(i>.5,.05,1);red1=.04;green1=0;blue1=.10;", "n=2;"),
    mode(MAX, 2),
    scope("j=floor(i*(n-1)+.5);e=j%3;f=floor(j/3)-14;x=f*if(e<1,.09,.9);y=if(e<1,.05,1.05);skip=(e!=1);red=.8;green=.1;blue=.7;", "n=87;"),
    scope("j=floor(i*(n-1)+.5);e=j%3;f=floor(j/3)+1+fr;y=.05+.95/(12.2-f);x=if(e<1,-1,1);skip=(e!=1);red=min(1,f*.09);green=.1;blue=.8*red;",
          "n=33;" + FULL + "fr=t*2-floor(t*2);"),
    scope("x=i*2-1;f=abs(x);y=.04-min(.7,getspec(f*.4+.01,.03,0)*(1.5+f*12));red=.05;green=.9;blue=1;", "n=120;"))

# ---- Weather and nature ----

add("Neon Rain",
    fade(9), mode(ADD, 1), scope(
        "j=floor(i*(n-1)+.5);e=j%3;c=floor(j/3);f=sin(c*91.7)*431.7;f=f-floor(f);l=c*.377+t*(1.1+f);l=l-floor(l);x=f*2.2-1.1+l*.08+if(e<2,0,-.012);y=l*2.4-1.3+if(e<2,.12+f*.1,0);skip=e<2;"
        + hue("f*6+t*.5", ".45", ".35"), "n=330;linesize=2;" + FULL),
    glow("j=floor(i*(n-1)+.5);f=t*(1.2+.1*sin(j*9))+j*.37;g=floor(f);f=f-g;x=sin(g*37.1+j*5.3);y=.93+.05*sin(g*3+j);sizex=.05+f*.25*(.6+lo);d=(1-f)*.5;" + hue("g*2+j", ".2", ".15")
         + "red=red*d;green=green*d;blue=blue*d;", "n=26;" + FULL))

add("Snow Globe",
    clear(0x050A18), mode(ADD), glow(
        "j=floor(i*(n-1)+.5);f=sin(j*12.99)*437.5;f=f-floor(f);l=j*.618+t*(.05+f*.10);l=l-floor(l);x=1.1*sin(j*4.1+.3*sin(t*.6+j)+t*.05);y=l*2.4-1.2;"
        "sizex=.04+f*f*.16;red=.35+f*.5;green=red;blue=red+.12;", "n=260;" + FULL),
    glow("r=i*6.2832+t*.3;x=cos(r)*.45*a;y=sin(r)*.45;sizex=.35+getspec(i*.4,.03,0)*(1+i*4);" + hue("r+t", ".2", ".18"), "n=12;" + FULL))

add("Pool Light",
    ramp(160, "red=pow(abs(cos(i*6.2832)),14);green=red;blue=red;"),
    warp("u=x*2.3;s=y*1.8;u=u+.35*sin(s*2.1+t*.9)+.2*sin(s*5-t*1.3);s=s+.35*sin(u*2.3-t*.8)+.2*sin(u*4.7+t*1.1);x=u*.5+.3*sin(s*3+t);y=0;", FULL, grid=(60, 45), wrap=True),
    layer(ramp(160, "red=pow(abs(cos(i*6.2832)),14);green=red;blue=red;"),
          warp("u=x*2;s=y*2.2;s=s+.35*sin(u*2.4+t*.7)+.2*sin(u*5.2-t);u=u+.35*sin(s*2-t*.9);x=s*.5+.3*sin(u*3-t);y=0;", FULL, grid=(60, 45), wrap=True), mix=L_ADD),
    palette(0x02304C, 0x0878A0, 0x30C0D0, 0xB0F8F0, 0xFFFFFF), blur(1))

JELLIES = ((-.45, -.30, 1.15, 0), (.42, -.05, .9, 2), (.05, -.6, .65, 4))
add("Jellyfish",
    fade(7), blur(2), warp("y=y-.004;", grid=(3, 30)), mode(ADD, 1),
    *[scope("j=floor(i*(n-1)+.5);c=floor(j/24);u=(j%24)/23;p=pow(.5+.5*sin(t*1.6),2)*.12+k*.08;"
            f"cx={x0}+.12*sin(t*.4+{q});cy={y0}+.15*sin(t*.3+{q * 2})-p*.6;f=(c/11-.5)*2;"
            f"x=cx+(f*(.26+p)*(1-u*.35)+.05*u*sin(u*7-t*3+c))*{s};y=cy+(u*.95+.06*sin(c*2))*{s};skip=(j%24)<1;"
            + hue(f"t*.3+{q}+u", ".4", ".3") + "red=red*(1-u);green=green*(1-u);blue=blue*(1-u);", "n=288;" + FULL, KICK)
      for x0, y0, s, q in JELLIES],
    *[scope("p=pow(.5+.5*sin(t*1.6),2)*.12+k*.08;"
            f"cx={x0}+.12*sin(t*.4+{q});cy={y0}+.15*sin(t*.3+{q * 2})-p*.6;r=3.1416+i*3.1416;j=1-j;l=if(j,1,.3);x=cx+cos(r)*(.27+p)*{s}*l;y=cy+sin(r)*(.42-p)*{s}*l;"
            + hue(f"t*.3+{q}", ".5", ".4"), "n=90;j=0;linesize=2;" + FULL, KICK)
      for x0, y0, s, q in JELLIES])

add("Ribbon Eels",
    layer(fade(2), warp("x=x+.004*sin(y*5+t);y=y+.004*cos(x*5-t);", FULL, grid=(20, 15)), mode(REPLACE, 9),
          *[scope(f"f=t*1.2-i*2.6+{j * 2.1};x=.75*sin(f*{.7 + j * .13})+.15*sin(f*2+{j});y=.65*cos(f*{.9 - j * .1})+.12*v*(1-i)+.1*sin(f*3);l=(1.1-i)*(.75+.35*sin(i*60-t*4));"
                  + hue(f"{j * 1.6}+i*2", ".5", ".5") + "red=red*l+.02;green=green*l+.02;blue=blue*l+.02;linesize=max(1,12*(1-i));", "n=120;" + FULL) for j in range(4)]))

add("Candle Room",
    layer(warp("y=y+.016;x=x+.004*sin(y*11+t*6)*(1-y);", FULL, grid=(24, 30)), fade(5), blur(2), mode(MAX),
          glow("j=floor(i*(n-1)+.5);x=(j-3)*.29;f=getspec(.01+j*.05,.04,0)*(1.5+j);y=.42-.12*sin(j*2.6);x=x+.01*sin(t*7+j*2);sizex=.16+f*.12+.02*sin(t*9+j);red=.95;green=.95;blue=.95;",
               "n=7;" + FULL)),
    FIRE,
    faces("j=floor(i*(n-1)+.5);g=j%2;e=floor(j/2);x1=(e-3)*.29-.035;x2=x1+.07;y1=.47-.12*sin(e*2.6);y2=if(g,1.1,y1);x3=if(g,x1,x2);x3=if(g,x1,x1);y3=1.1;x2=x1+.07;y2=if(g,1.1,y1);"
          "x1=if(g,x2,x1);red1=.42;green1=.30;blue1=.20;", "n=14;"))

add("Thunderhead",
    layer(ramp(128, "red=.5-.5*cos(i*6.2832);green=red;blue=red;"),
          warp("u=x*1.2+t*.12;s=y*1.5;f=sin(u*2.1+t*.2)*cos(s*1.7);f=f+.5*sin(u*4.3+s*3.1-t*.3+f);f=f+.27*sin(s*8.1+u*6.3+f*2);f=f+.15*sin(u*15+f*3-s*9);x=f*.55;y=0;",
               FULL, grid=(64, 48), wrap=True)),
    tint("red=red*(.22+fl);green=green*(.24+fl);blue=blue*(.34+fl);", TICK + "fl=k*k*.35;", KICK),
    layer(fade(20), mode(ADD, 2),
          scope("r=r+(rand(1000)/500-1)*.09;x=px+r;y=i*1.5-1;f=k*1.2-.5;red=f;green=f;blue=f*1.2;skip=(f<0)+(i<.01);", "n=36;r=0;linesize=3;" + FULL, "k=1;px=rand(1000)/700-.7;"), mix=L_ADD))

add("Loose Pipework",
    fade(5), mode(MAX, 6),
    scope("j=floor(i*(n-1)+.5);e=j%9;c=floor(j/9);o=if(c>83,1,-1);c=c%84;f=c%12;g=floor(c/12);"
          "u=o*if(sin(f*12.9+g*78.2+floor(t*.5+f*.13+g*.29)*3.7)>0,1,-1);r=e/8*1.5708;"
          "x=(f-5.5)*.182+u*.091*(1-cos(r));y=(g-3)*.291+o*.1455*(1-sin(r));skip=e<1;" + hue("f*.4+g*.5+t+k", ".5", ".5"),
          "n=1512;" + FULL, KICK),
    blur(2))

# ---- Drawing machines ----

add("Spirograph Office",
    fade(12), mode(ADD, 1),
    scope("j=i*6.2832*rn+t*.2;x=((1-g)*cos(j)+g*.8*cos(j*(1-g)/g))*.85*a;y=((1-g)*sin(j)-g*.8*sin(j*(1-g)/g))*.85;" + hue("i*6.2832+t", ".5", ".45"),
          "n=700;rn=11;g=(2+gt+.02*sin(t*.5)+k*.02)/11;" + FULL, "k=1;c=c+1;gt=if(c%6,gt,rand(6));", "gt=2;"),
    blur(2))

add("Sunflower Seeds",
    fade(10), trail(glow(
        "j=i*n;r=j*(2.39996+.0006*sin(t*.4));d=sqrt(i)*.95;f=getspec(i*.45+.005,.02,0)*(1.4+i*7);x=cos(r+t*.15)*d*a;y=sin(r+t*.15)*d;sizex=.035+.09*min(1,f)+.02*k;"
        + hue("i*4-t", ".5", ".4"), "n=560;" + FULL, KICK)))

add("Shape Shifter",
    layer(fade(2), warp("d=d*.97;r=r-.012;", polar=True, grid=(16, 12)), mode(MAX, 2),
          scope("r=i*6.2832;f=pow(pow(abs(cos(m*r/4)),n2)+pow(abs(sin(m*r/4)),n3),-1/n1);d=min(1.4,f)*(.33+v*.12+k*.1);x=cos(r+t*.3)*d*a;y=sin(r+t*.3)*d;red=1;green=1;blue=1;",
                "n=240;m=m*.95+tm*.05;n1=n1*.95+t1*.05;n2=n2*.95+t2*.05;n3=n2;" + FULL,
                "k=1;tm=2+rand(8);t1=.6+rand(30)/10;t2=.6+rand(40)/10;", "m=5;tm=5;n1=1;t1=1;n2=1.5;t2=1.5;")), CANDY)

add("Strange Attractor",
    layer(fade(5), blur(2), mode(ADD), scope(
        "xn=sin(aa*yo)+cc*cos(aa*xo);yo=sin(bb*xo)+dd*cos(bb*yo);xo=xn;x=xo*.42;y=yo*.45;red=.3;green=.3;blue=.3;",
        "n=6000;" + FULL + "aa=-1.4+.25*sin(t*.11);bb=1.6+.2*cos(t*.13)+k*.02;cc=1+.2*sin(t*.17);dd=.7+.2*cos(t*.07);", KICK, "xo=.1;yo=.1;", dots=True)), SYNTH)

add("Lorenz Butterfly",
    fade(5), mode(ADD, 1), scope(
        "loop(3,dx=10*(ly-lx);dy=lx*(ro-lz)-ly;dz=lx*ly-2.667*lz;lx=lx+dx*.004;ly=ly+dy*.004;lz=lz+dz*.004);px=lx*.055;py=ly*.05;pz=(lz-25)*.055;" + SPIN
        + "red=.35+.35*sin(lz*.12+t);green=.25+.2*sin(lx*.2);blue=.55;skip=i<.002;", "n=900;ro=28+lo*8;" + FULL + turn("1.4", "0", "t*.3"), "", "lx=1;ly=1;lz=20;"),
    blur(2), warp("d=d*.99;", polar=True, grid=(3, 3)))

add("Fern Gully",
    layer(fade(9), mode(ADD), scope(
        "r=rand(1000)/1000;g=xo;xo=if(r<.01,0,if(r<.86,.85*g+c1*yo,if(r<.93,.2*g-.26*yo,-.15*g+.28*yo)));"
        "yo=if(r<.01,.16*yo,if(r<.86,-c1*g+.85*yo+1.6,if(r<.93,.23*g+.22*yo+1.6,.26*g+.24*yo+.44)));x=xo*.24*a;y=1.0-yo*.19;red=.4;green=.4;blue=.4;",
        "n=5000;c1=.04+.05*sin(t*.8)+.04*k;" + FULL, KICK, dots=True), blur(2)), ACID)

# ---- Living pictures ----

def turing():
    """Near neighbors help, far ones hinder: spots and stripes grow by themselves."""
    from math import exp
    near = [[exp(-(x * x + y * y) / 3.4) for x in range(-3, 4)] for y in range(-3, 4)]
    far = [[exp(-(x * x + y * y) / 11.) for x in range(-3, 4)] for y in range(-3, 4)]
    a, b = sum(map(sum, near)), sum(map(sum, far))
    return [[round(400 * (near[y][x] / a - .93 * far[y][x] / b)) for x in range(7)] for y in range(7)]


add("Circuit Grower",
    layer(warp("d=d*(.996-.012*k);r=r+.002*sin(t*.3);", FULL, KICK, polar=True, grid=(8, 6)), kernel(turing(), 60),
          mode(ADD, 3), scope("r=i*6.2832;d=.25+v*.4;x=cos(r)*d*a+.4*sin(t);y=sin(r)*d+.4*cos(t*.8);red=.5;green=.5;blue=.5;", "n=70;" + FULL)), DEEP)

add("Cell Culture",
    layer(kernel([[1, 1, 1], [1, -1, 1], [1, 1, 1]], 5), blur(1), tint("f=red;red=if(f>.62,1.15-f,f*1.12);green=red;blue=red;", moving=False),
          warp("d=d*(.992-.015*k);r=r+.004;", FULL, KICK, polar=True, grid=(12, 9)), mode(ADD), glow(
              "x=.7*sin(t*1.7+i*5);y=.7*cos(t*1.3+i*3);sizex=.2+lo*.3;red=.35;green=.35;blue=.35;", "n=4;" + FULL)), TOXIC)

add("Ink Drop",
    layer(fade(1), blur(2), warp("u=x;s=y;x=u+.007*sin(s*5+t)+.004*sin(s*11-t*1.4+u*3);y=s+.007*sin(u*5-t*.8)+.004*sin(u*12+t*1.1)-.0025;", FULL, grid=(36, 28)), mode(MAX),
          glow("x=px+.05*sin(t*5+i*9);y=py+.05*cos(t*4+i*7);sizex=.15+k*.5;f=min(1,k*1.5);red=f;green=f;blue=f;skip=k<.1;", "n=6;" + FULL, "k=1;px=rand(1600)/1000-.8;py=rand(1400)/1000-.8;"),
          glow("r=t*.7+i*4;x=.7*sin(r*1.3+i);y=.7*cos(r*.9+i*2);sizex=.05+mi*.12;red=.8;green=.8;blue=.8;", "n=3;" + FULL)),
    palette(0xF6F0E0, 0xA8C0D0, 0x3060A0, 0x182060, 0x080820))

add("Smoke Signals",
    layer(fade(1), warp("u=x;x=x+.006*sin(y*6+t*1.1)*(1.2-y);y=y+.012+.004*sin(u*9+t);", FULL, grid=(24, 30)), mode(MAX),
          glow("x=(i*2-1)*.55+.03*sin(t*3+i*20);f=getspec(.01+i*.3,.04,0)*(2+i*7);y=.88;sizex=.18+min(.4,f*.4);f=min(1,.45+f*1.6);red=f;green=f;blue=f;", "n=5;" + FULL)),
    palette(0x0A0610, 0x34284A, 0x785A88, 0xC898A8, 0xFFE8D0))

add("Engraved Waves",
    layer(fade(3), warp("y=y*.98;x=x*.99;", grid=(3, 3)), mode(MAX, 4),
          scope("x=i*2.1-1.05;y=.35*sin(i*4+t)+v*.5;red=1;green=1;blue=1;", "n=200;" + FULL),
          scope("r=i*6.2832;x=cos(r)*(.3+v*.2)*a;y=sin(r)*(.3+v*.2);red=.8;green=.8;blue=.8;", "n=120;" + FULL)),
    kernel([[-2, -1, 0], [-1, 1, 1], [0, 1, 2]], 2, absolute=True), GOLD)

add("Comic Ink",
    ramp(128, "red=1-abs(i*2-1);green=red;blue=red;"),
    warp("x=sin(x*2.4+t)+sin(y*2.8-t*.7)+.6*sin((x-y)*3+t*.5)+lo*.3+k*.1;y=0;", FULL, KICK, grid=(56, 42), wrap=True),
    # flat colors with a black line between them
    palette(*[stop for j, c in enumerate([0x3A1C70, 0xE83060, 0xFF8C28, 0xFFD838, 0x40C8B0, 0xF8F4E8])
              for stop in ((j * 43, 0x100818), (j * 43 + 5, 0x100818), (j * 43 + 7, c), (j * 43 + 41, c))]))

add("Chroma Ghosts",
    fade(5), warp("x=x*.985;y=y*.985;", grid=(3, 3)), mode(ADD, 3),
    *[scope(f"l=t-{j * .09};r=i*6.2832+l;d=.42+.2*sin(r*3+l*2)+getosc(i*.8,.01,0)*.25;x=(cos(r)*d*1.1+.35*sin(l*1.1))*a;y=sin(r)*d+.3*cos(l*.9);"
            f"red={c[0]};green={c[1]};blue={c[2]};", "n=140;" + FULL) for j, c in enumerate([(.8, .05, .05), (.05, .8, .05), (.05, .05, .9)])])

add("Worn Tape",
    ramp(192, "f=floor(i*6.99)+1;red=.75*(((f+3)%4)<2)+.08;green=.75*(f<5)+.08;blue=.75*(f%2)+.08;"),
    warp("u=y*30;x=x+getosc(.5+y*.45,.01,0)*.25+.012*sin(y*90+t*40)+if(abs(y-tr)<.08,.12*sin(y*300),0);y=y+k*.12;", FULL + "tr=1.3-(t*.35-floor(t*.35))*2.6;", KICK, grid=(8, 100), wrap=True),
    mode(ADD, 2), scope("x=i*2-1;y=v*.6;red=.6;green=.6;blue=.6;", "n=200;"),
    layer(clear(0xFFFFFF), scope("j=floor(i*(n-1)+.5);e=j%3;y=floor(j/3)/40*2-1;x=if(e<2,-1,1);skip=e<2;red=.6;green=.6;blue=.6;", "n=123;linesize=h/160;"), mix=L_MULTIPLY),
    part(24, ints(1, 0, 1, 25, 0)))

add("Deep Radar",
    layer(fade(3), mode(MAX, 4), scope("d=i;x=cos(t*1.6)*d*.92*a;y=sin(t*1.6)*d*.92;red=.75;green=.75;blue=.75;", "n=2;" + FULL),
          glow("j=floor(i*(n-1)+.5);r=t*1.6-.02;d=.15+j*.1;f=getspec(.02+j*.06,.04,0)*(3+j*4);x=cos(r)*d*a;y=sin(r)*d;skip=f<.35;sizex=.05+min(.12,f*.12);red=1;green=1;blue=1;", "n=8;" + FULL)),
    palette(0x000A04, 0x00381A, 0x00A048, 0x70FFA0, 0xF0FFF0),
    mode(ADD, 1), scope("j=floor(i*(n-1)+.5);r=(j%49)/48*6.2832;d=(floor(j/49)+1)*.23;x=cos(r)*d*a;y=sin(r)*d;skip=(j%49)<1;red=.02;green=.25;blue=.12;", "n=196;" + FULL))

GEAR = ("j=floor(i*(n-1)+.5);g=j%4;e=floor(j/4);r=e*6.2832/m+v0;s=6.2832/m;x1=cx;y1=cy;"
        "d=r0*if(g<2,.86,1);r2=if(g<2,r,r+s*.15);r3=if(g<2,r+s,r+s*.6);x1=if(g<2,cx,cx+cos(r+s*.5)*r0*.5*a);y1=if(g<2,cy,cy+sin(r+s*.5)*r0*.5);"
        "x2=cx+cos(r2)*d*a;y2=cy+sin(r2)*d;x3=cx+cos(r3)*d*a;y3=cy+sin(r3)*d;l=.7+.3*sin(e*18.85/m);")
add("Clockwork",
    clear(0x100804),
    *[faces(GEAR + f"red1={c[0]}*l;green1={c[1]}*l;blue1={c[2]}*l;", f"n={m}*4;m={m};cx={cx}*a;cy={cy};r0={r0};q=q+(.006+k*.05)*{40 / m * d};v0=q;" + FULL, KICK)
      for m, cx, cy, r0, d, c in ((40, -.35, .1, .62, 1, (.62, .42, .14)), (24, .60, .1, .372, -1, (.75, .72, .66)), (16, .88, -.42, .25, 1, (.70, .33, .18)),
                                  (20, .35, .72, .31, 1, (.55, .50, .25)), (12, -.35, .1, .18, 1, (.25, .15, .08)), (30, -1.02, -.62, .46, -1, (.5, .28, .16)))],
    bump("x=.5+.3*cos(q);y=.4;q=q+.02;", depth=45), blur(2))

add("Beat Shutter",
    ramp(), warp("e=sqrt(x*x+y*y*a*a);x=sin(e*5-t*2)+.8*sin(4*atan2(y*a,x)+t);y=0;", FULL, grid=(56, 42), wrap=True), SYNTH,
    faces("j=floor(i*(n-1)+.5);r=j*.7854+op*1.4+t*.2;x1=cos(r)*op*a;y1=sin(r)*op;x2=cos(r+.35)*3*a;y2=sin(r+.35)*3;x3=cos(r+1.6)*3*a;y3=sin(r+1.6)*3;l=.05+.07*(j%2)+.02*sin(r);red1=l;green1=l*.8;blue1=l*1.5;",
          "n=8;op=.16+k*.75;" + FULL, KICK))

add("Planet Rise",
    layer(ramp(), warp("u=x+.25;s=(y-.15)*a;e=u*u+s*s;f=sqrt(max(.0001,.2-e));l=u/(f+.12)*.5+t*.35;x=sin(l*3+sin(s*9))+.7*sin(s*14+sin(l*5))+.3*sin(l*11-s*8);y=0;x=x*.6;", FULL, grid=(56, 42), wrap=True),
          palette(0x04143C, 0x0C4888, 0x2890C0, 0xD8C890, 0x4C8838, 0xF0F8FF),
          layer(clear(), faces("r1=i*6.4;r2=r1+.13;x1=-.25;y1=.15;x2=x1+cos(r1)*.44;y2=y1+sin(r1)*.44/a;x3=x1+cos(r2)*.44;y3=y1+sin(r2)*.44/a;red1=1;green1=1;blue1=1;", "n=50;a=h/w;"),
                mode(SUB), glow("x=.12;y=.55;sizex=2.1;red=.9;green=.9;blue=.85;", "n=1;"), mix=L_MULTIPLY), clean=True),
    mode(ADD), glow("j=floor(i*(n-1)+.5);x=sin(j*91.7+t*.003);y=sin(j*47.3);d=sqr(x+.25)+sqr((y-.15)*a);skip=d<.2;sizex=.025+.05*abs(sin(j*5));red=.7;green=.75;blue=.9;", "n=130;" + FULL),
    glow("r=t*.5+i*2;x=-.25+cos(r)*.8;y=.15+sin(r)*.25-cos(r)*.35;skip=(sin(r)<0)*(abs(cos(r))<.6);sizex=.16;red=.8;green=.75;blue=.7;", "n=1;" + FULL))

add("Paint Splatter",
    warp("y=y-.0015*(1+sin(x*40));", grid=(80, 3)), mode(REPLACE),
    faces("j=floor(i*(n-1)+.5);e=j%10;c=floor(j/10);f=sin(c*37.7+sd)*713.3;f=f-floor(f);g=sin(c*91.1+sd*1.7)*331.9;g=g-floor(g);d=if(c<1,0,.12+f*.42);r0=if(c<1,.15,.055*(1-f*.8));"
          "cx=px+cos(g*6.2832)*d*a;cy=py+sin(g*6.2832)*d;r=e*.6283;x1=cx;y1=cy;x2=cx+cos(r)*r0*a;y2=cy+sin(r)*r0;x3=cx+cos(r+.65)*r0*a;y3=cy+sin(r+.65)*r0;" + hue("sd", ".55", ".45")
          + "red1=red;green1=green;blue1=blue;skip=(hit<1);", "n=280;hit=hit-1;f=hit<-100;hit=if(f,1,hit);sd=if(f,sd+2.1,sd);px=if(f,rand(1700)/1000-.85,px);py=if(f,rand(1600)/1000-.85,py);" + FULL,
          "hit=2;sd=sd+2.1;px=rand(1700)/1000-.85;py=rand(1600)/1000-.85;", "sd=1;"),
    fade(1, 0x201828))

# On beats, or after a pause in music without any.
launch = ("age=if(f,0,age);px=if(f,rand(1500)/1000-.75,px);"
          "py=if(f,rand(800)/1000-.75,py);cl=if(f,rand(628)/100,cl);sz=if(f,.45+rand(40)/100,sz);")
add("Fireworks Finale",
    fade(4), blur(2), trail(*[glow(
        "j=floor(i*(n-1)+.5);u=(j+.5)/n*2-1;r=j*2.39996;e=sqrt(1-u*u);d=(1-exp(-age*3))*sz;x=px+cos(r)*e*d*a;y=py+u*d+age*age*.22;f=max(0,1-age*.75);"
        "sizex=.05+f*.04;red=f*(.35+.4*cos(cl));green=f*(.35+.4*cos(cl-2.1));blue=f*(.35+.4*cos(cl+2.1));skip=f<=0;",
        "n=130;age=age+.018;f=age>1.9;" + launch + FULL,
        f"c=c+1;f=(c%3)=={m};" + launch, f"age={m * .4};px={m * .5 - .5};py=-.3;sz=.6;cl={m * 2};")
        for m in range(3)]))

add("Temple Rays",
    layer(trail(glow("j=floor(i*(n-1)+.5);r=j*.8976+t*.4;d=.25+.12*sin(t+j*2);x=cos(r)*d*a;y=sin(r)*d;sizex=.12+getspec(.01+j*.05,.04,0)*(1+j);red=1;green=1;blue=1;", "n=7;" + FULL)),
          warp("x=x*.96;y=y*.96;", grid=(3, 3)), fade(4),
          layer(restore(3), warp("x=x*.9;y=y*.9;", grid=(3, 3)), mix=L_MAX), save(3)), SYNTH)


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for name, data in PRESETS.items():
        (folder / f"{name}.avs").write_bytes(data)
    print(len(PRESETS), "presets are in", folder)
