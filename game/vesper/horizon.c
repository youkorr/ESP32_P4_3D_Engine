/* Offline matte paintings. Build on a host, emit aligned RGB565 constants.
 * All generated from a fixed seed, including the cloud belts and city lights. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>

typedef struct { float r,g,b; } C;
#define RGB(a,b,c) ((C){a,b,c})
#define W 640
#define H 360
static C sky[H][W];
static uint32_t hash(int x,int y)
{
    uint32_t h=0x938cd1u*(unsigned)x+0x9ab8e47u*(unsigned)y;
    h=(h^(h>>16))*0x7feb352du;
    h=(h^(h>>15))*0x846ca68bu;
    return h^(h>>16);
}
static float rnd(int x,int y){return (hash(x,y)>>8)/16777216.f;}
static float sat(float a){return fminf(1,fmaxf(0,a));}
static float smooth(float a){a=sat(a);return a*a*(3-2*a);}
static float mix(float a,float b,float t){return a+(b-a)*t;}
static C blend(C a,C b,float t){t=sat(t);return RGB(mix(a.r,b.r,t),mix(a.g,b.g,t),mix(a.b,b.b,t));}
static C glow(C a,C b,float t){return RGB(a.r+b.r*t,a.g+b.g*t,a.b+b.b*t);}
static float noise(float x,float y)
{
    int i=floorf(x),j=floorf(y);
    float u=smooth(x-i),v=smooth(y-j);
    return mix(mix(rnd(i,j),rnd(i+1,j),u),mix(rnd(i,j+1),rnd(i+1,j+1),u),v);
}
static float cloud(float x,float y)
{
    float w=.49f,s=0;
    for(int i=0;i<7;i++){
        s+=noise(x,y)*w;
        float xx=x*1.86f+y*.72f+81;
        y=y*1.86f-x*.72f+35;
        x=xx;w*=.52f;
    }
    return s;
}
static float sq(float a){return a*a;}
static float halo(float d,float s){return expf(-fabsf(d)/s);}
static C stars(C c,int x,int y,float k)
{
    int u=x/22,v=y/22;
    float dx=x-u*22-4-14*rnd(u,13+v),dy=y-v*22-4-14*rnd(u,57+v);
    float f=rnd(u,v);
    if(f>.82f){
        float l=expf(-.19f*(dx*dx+dy*dy))+.62f*(halo(dx,.47f)*halo(dy,3)+halo(dx,2.1f)*halo(dy,.47f));
        c=glow(c,RGB(135,184,255),k*(f-.82f)*l*5);
    }
    if(rnd(x,y)>.993f)c=glow(c,RGB(178,208,255),k*(.2f+.8f*rnd(y,x)));
    return c;
}
static C world(C c,float x,float y,int j)
{
    float r=j==0?121:j==1?57:82;
    float u=x-(j==0?449:j==1?136:465),v=y-(j==0?102:j==1?77:89);
    float rr=hypotf(u,v),d=rr-r;
    C light=j==0?RGB(46,189,245):j==1?RGB(255,244,202):RGB(255,110,57);
    float angle=(v+u*.247f);
    float ring=hypotf(u,angle*5.8f)/r;
    float band=(ring>1.17f && ring<1.88f)?(.26f+.3f*noise(ring*99,8)+.22f*sinf(ring*56)):0;
    if(ring>1.51f&&ring<1.60f)band*=.04f;
    if(ring>1.88f&&ring<1.90f)band=.85f;
    c=glow(c,light,halo(d,23)*.46f+halo(d,5)*.51f);
    if(d<0){
        float z=sqrtf(fmaxf(0,1-sq(rr/r)));
        float latitude=v/r+.24f*u/r+z*.13f;
        float m=cloud(17+u*.032f,latitude*9+z);
        float n=cloud(11+u*.052f+m,latitude*23+m*4);
        float l=sat(-.68f*u/r-.65f*v/r-.17f*z+.11f);
        C base=blend(RGB(9,12,39),RGB(45,34,81),.6f*m+.3f*v/r);
        C day=blend(RGB(12,65,136),RGB(39,188,192),smooth((m-.48f)*12));
        day=blend(day,RGB(253,245,218),smooth((n-.42f)*5));
        if(j==1)day=blend(RGB(191,113,159),RGB(255,230,191),n);
        if(j==2)day=blend(RGB(203,42,71),RGB(255,223,137),n+.18f);
        c=blend(base,day,j==0?sqrtf(l):.55f+.45f*l);
        if(j==0&&m>.53f&&rnd(x,y)>.89f)c=glow(c,RGB(255,167,66),(1-l)*rnd(y,x));
        c=glow(c,light,(.14f+1.15f*l)*(halo(d,11)+halo(d,1.8f)));
    }
    if(j!=1&&(d>0||angle>0))c=blend(c,j==0?RGB(181,218,238):RGB(255,182,117),band);
    return c;
}
static C orbit(int x,int y)
{
    float line=y-190+x*.31f;
    float f=cloud(x*.009f+10,line*.014f+11),n=cloud(x*.014f+f*2,line*.03f+f*3);
    C c=blend(RGB(4,7,24),RGB(35,24,80),f);
    c=glow(c,RGB(103,46,132),sat(n*1.6f-.45f)*halo(line,112)*1.5f);
    c=glow(c,RGB(43,142,214),sat(f*2-1)*halo(line+48,44));
    c=world(stars(c,x,y,1),x,y,0);
    float e=y-246-sq(x-275)*.00057f;
    float light=halo(x-212,90);
    if(e>0){
        float m=cloud(x*.017f,12*logf(e+50));
        float n=cloud(x*.034f+m,33*logf(e+26)+3*m);
        c=blend(RGB(6,11,34),RGB(28,66,132),n);
        c=glow(c,RGB(46,111,135),sat((m+n-1)*2)*halo(e,67));
        c=glow(c,RGB(255,182,83),sat(4*m-2.37f)*sq(rnd(x,y))*.72f);
    }
    c=glow(c,RGB(40,127,254),halo(e,21)+halo(e,3));
    c=glow(c,RGB(255,181,108),(halo(e,7)+.5f*halo(e,43))*light);
    return glow(c,RGB(255,255,255),halo(e,1.36f)+halo(y-248,.85f)*light);
}
static C descent(int x,int y)
{
    float t=y/200.f;
    float d=hypotf(x-438,y-106);
    C c=blend(RGB(25,34,95),RGB(251,127,104),smooth(t*1.25f));
    c=world(stars(c,x,y,sat(1-t*1.5f)),x,y,1);
    c=glow(c,RGB(246,139,61),halo(d,79)*1.47f);
    if(d<27)c=RGB(255,255,219);
    for(int k=0;k<4;k++){
        float f=1+k*.6f,u=x*.012f/f+47*k,v=y*.036f/f;
        float m=cloud(u,v),n=cloud(u*1.4f+3*m,v*1.2f+1.4f*m);
        float top=138+56*k-58*sq((x-340)/330.f);
        float a=(y-top)/f+100*(m-.47f)+37*(n-.5f);
        C lit=blend(RGB(232,87,107),RGB(255,223,135),halo(x-438,220));
        C shade=blend(RGB(106,45,103),RGB(15,18,55),k*.31f);
        C puff=blend(shade,lit,halo(a,12)+sat((n-.46f)*2)*.6f);
        c=blend(c,puff,smooth(a*.31f));
    }
    return c;
}
static C night(int x,int y)
{
    float t=y/167.f;
    C c=blend(RGB(10,9,42),RGB(119,33,111),sat(t));
    c=glow(c,RGB(142,39,14),sq(sat(t)));
    c=world(stars(c,x,y,.81f),x,y,2);
    float f=cloud(x*.011f,y*.085f);
    c=blend(c,RGB(243,109,119),sat((f-.44f)*3)*sat(t));
    for(int i=0;i<3;i++){
        float h=181-65*cloud(x*.016f,i*8+27)-14*noise(x*.088f,1+i)+i*17;
        if(y>h)c=blend(RGB(136,44,106),RGB(28,17,68),i*.39f);
    }
    return c;
}
static void city(void)
{
    for(int row=0;row<3;row++){
        for(int x=0;x<W;){
            int w=3+hash(x,row)%(7+row*6);
            int y=167+row*11-(hash(x,row+300)%53)*(0.7f+sq((x-300)/300.f)*1.1f);
            C wall=blend(RGB(84,39,102),RGB(13,17,54),row*.48f);
            for(int i=x;i<x+w&&i<W;i++)for(int j=y;j<=194;j++){
                C c=i==x+w-1?glow(wall,RGB(84,37,48),1):wall;
                if((j-y)%4==1 && i%3 && rnd(i/3,j)>.7f)c=glow(c,RGB(84,81,98),rnd(i,j));
                if(j==y && w>7)c=RGB(233,94,105);
                sky[j][i]=c;
            }
            if(x+1<W&&w>6){
                int mast=y-4-hash(x,12)%22;
                for(int j=mast;j<y;j++)sky[j][x+1]=wall;
                sky[mast][x+1]=RGB(255,155,134);
            }
            x+=w+1;
        }
    }
    for(int y=195;y<H;y++)for(int x=0;x<W;x++){
        float v=(y-195)/165.f;
        int u=(x+W+(int)((noise(x*.045f,y*3)-.5f)*(12+v*80)))%W;
        C c=blend(sky[194-(int)((y-195)*.92f)][u],RGB(6,18,56),.4f+v*.54f);
        float rip=powf(noise(x*.065f,y*6),5);
        sky[y][x]=glow(c,RGB(62,171,210),rip*.6f);
    }
}
static int byte(float a){return (int)fminf(255,fmaxf(0,a));}
int main(void)
{
    puts("#include <stdint.h>\nconst uint16_t plate[3][360][640] __attribute__((aligned(64)))={");
    for(int i=0;i<3;i++){
        for(int y=0;y<H;y++)for(int x=0;x<W;x++)
            sky[y][x]=i==0?orbit(x,y):i==1?descent(x,y):night(x,y);
        if(i==2)city();
        puts("{");
        for(int y=0;y<H;y++){
            putchar('{');
            for(int x=0;x<W;x++){
                C c=sky[y][x];
                float d=8*rnd(y,x)-.5f;
                int a=byte(c.r+d)>>3,b=byte(c.g+d*.5f)>>2,k=byte(c.b+d)>>3;
                printf("%d,",(a<<11)|(b<<5)|k);
            }
            puts("},");
        }
        puts("},");
    }
    puts("};");
    return ferror(stdout);
}
