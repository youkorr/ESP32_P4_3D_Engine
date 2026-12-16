#include "flight.h"
#include <stdlib.h>

static unsigned roll(Flight *f)
{
    f->rand=f->rand*1664525u+1013904223u;
    return f->rand>>12;
}

void begin_flight(Flight *f,int stage,int score)
{
    *f=(Flight){.stage=stage,.score=score,.shield=6,.charge=100,.x=320,.y=142,.lock=-1,
                .core={16,16,36},.rand=923+stage};
}

void node(const Flight *f,int i,float *x,float *y)
{
    float t=(f->t-BOSS)*.017f;
    float bias=i==0?-1:i==1?1:0;
    *x=320+103*sinf(.68f*t)+bias*105;
    *y=126+39*sinf(1.13f*t)+bias*13*sinf(t)+clip((t-1.6f)*100,-155,0)+(i==2?7:0);
}
static void sparks(Flight *f,float x,float y,int count)
{
    for(int i=0;i<SPARKS&&count;i++){
        if(f->spark[i].life)continue;
        float a=.0137f*roll(f),v=1+roll(f)%70*.105f;
        f->spark[i]=(Spark){9+(int)(roll(f)%21),x,y,v*cosf(a),v*sinf(a)};
        count--;
    }
}
static void attack(Flight *f,float x,float y,float off)
{
    for(int i=0;i<BOLTS;i++)if(!f->bolt[i].life){
        int n=83-f->stage*10;
        f->bolt[i]=(Bolt){n,n,x,y,ship_x(f)+off,ship_y(f)};
        return;
    }
}
static void hit(Flight *f)
{
    if(f->invul||f->finish)return;
    f->hurt=17;f->invul=83;f->shield--;f->streak=0;
    f->event|=1<<HURT;
    f->charge=(int)clip(f->charge+19,0,100);
}
static void destroy(Flight *f,Foe *p)
{
    sparks(f,p->x,p->y,22);
    f->event|=1<<SLAM;
    f->combo=145;
    if(f->streak<9)f->streak++;
    f->score+=(p->kind==WARDEN?250:100)*f->streak;
    f->destroyed++;
    f->charge=(int)clip(f->charge+8,0,100);
}
static void spawn(Flight *f,int kind,int seed)
{
    for(int i=0;i<FOES;i++)if(!f->foe[i].hp){
        f->foe[i]=(Foe){.hp=kind==WARDEN?6:kind==MINE?1:3,.kind=kind,.seed=seed};
        break;
    }
}
static void traffic(Flight *f)
{
    int t=f->t;
    if(!boss(f)){
        int gap=86-f->stage*18;
        if(t%gap==32){
            int k=t/gap;
            spawn(f,k%4==3?WARDEN:SCOUT,k*5+f->stage);
            if(k%3==2)spawn(f,SCOUT,k*5+3);
        }
        if(t%317==240)spawn(f,MINE,t/317+2);
    }
    if(t%500==384)spawn(f,CELL,t/500);
    for(int i=0;i<FOES;i++){
        Foe *p=f->foe+i;
        if(!p->hp)continue;
        int a=++p->age,k=p->seed;
        if(p->blink)p->blink--;
        float base=115+(k*83%405);
        float b=a*.026f+k;
        float intro=clip(a/80.f,0,1);
        p->bank=cosf(b)*26;
        p->z=82-54*intro-clip((a-202)*.34f,0,23);
        p->x=320+(base-320)*(.62f+.38f*intro)+sinf(b)*54;
        p->y=125+52*cosf(k*1.83f+a*.021f)+12*sinf(b);
        if(p->kind>=MINE){
            p->y=119+23*sinf(b)+a*.18f;
            p->z=66-a*.36f;
            if(p->kind==CELL && distance2(p->x-f->x,p->y-f->y)<46*46){
                if(f->shield<6)f->shield++;
                f->score+=200; f->bonus=42; f->event|=1<<CHIME; p->hp=0;
            }else if(a>=154){
                if(p->kind==MINE && fabsf(ship_x(f)-p->x)<49)hit(f);
                p->hp=0;
            }
        }else{
            if(a==90 || (p->kind==WARDEN && a==172))attack(f,p->x,p->y,0);
            if(a>202){p->y-=(a-202)*3.4f;p->x+=(a-202)*(base<320?-3.2f:3.2f);}
            if(a>=255)p->hp=0;
        }
    }
}
/* Lock in screen space. A short flash latches the contact point even on the last hit. */
static void engage(Flight *f)
{
    float best=53*53;
    f->lock=-1;
    for(int i=0;i<FOES+3;i++){
        float x,y;
        if(i<FOES){
            Foe *p=f->foe+i;
            if(!p->hp||p->kind==CELL)continue;
            x=p->x;y=p->y;
        }else{
            if(!boss(f)||!f->core[i-FOES]||(i==FOES+2&&(f->core[0]||f->core[1])))continue;
            node(f,i-FOES,&x,&y);
        }
        float d=distance2(f->x-x,f->y-y);
        if(d<best){best=d;f->lock=i;f->aimx=x;f->aimy=y;}
    }
    if(f->lock<0||f->t%7)return;
    f->beam=4; f->hitx=f->aimx; f->hity=f->aimy;
    f->event|=1<<SHOT;
    sparks(f,f->aimx,f->aimy,4);
    if(f->lock<FOES){
        Foe *p=f->foe+f->lock;p->blink=3;
        if(--p->hp==0)destroy(f,p);
    }else{
        int i=f->lock-FOES;
        f->flash[i]=3;
        if(--f->core[i]==0){
            sparks(f,f->aimx,f->aimy,34);
            f->event|=1<<SLAM;
            f->score+=1500;
            if(i==2){
                f->finish=1;
                f->score+=5000+500*f->shield;
                memset(f->bolt,0,sizeof f->bolt);
                memset(f->foe,0,sizeof f->foe);
            }
        }
    }
}

int fly(Flight *f,Stick in)
{
    f->t++;
    if(f->hurt)f->hurt--;
    if(f->invul)f->invul--;
    if(f->pulse)f->pulse--;
    if(f->beam)f->beam--;
    if(f->bonus)f->bonus--;
    if(f->combo && !--f->combo)f->streak=0;
    for(int i=0;i<3;i++)if(f->flash[i])f->flash[i]--;
    for(int i=0;i<SPARKS;i++){
        Spark *p=f->spark+i;
        if(p->life){
            p->x+=p->dx;p->y+=p->dy;p->dy+=.11f;p->life--;
        }
    }
    if(f->finish){
        f->x+=(320-f->x)*.045f;f->y+=(142-f->y)*.045f;f->dx*=.9f;f->dy*=.9f;
        f->lock=-1;
        if(f->finish<76&&f->finish%9==0){
            sparks(f,210+roll(f)%220,75+roll(f)%96,18);f->event|=1<<SLAM;
        }
        return ++f->finish>=280?WIN:FLY;
    }
    float dx=in.absolute?clip((in.x-f->x)*.24f,-10,10):in.x*6.4f;
    float dy=in.absolute?clip((in.y-f->y)*.24f,-8,8):in.y*4.65f;
    f->dx+=(dx-f->dx)*.36f;f->dy+=(dy-f->dy)*.36f;
    f->x=clip(f->x+f->dx,58,582); f->y=clip(f->y+f->dy,51,221);
    if(f->charge<100 && f->t%9==0)f->charge++;
    if(in.burst && f->charge==100){
        f->charge=0;f->pulse=30;f->invul=90; f->event|=1<<NOVA;
        memset(f->bolt,0,sizeof f->bolt);
        for(int i=0;i<FOES;i++)if(f->foe[i].hp&&f->foe[i].kind!=CELL){
            f->foe[i].hp=0;destroy(f,f->foe+i);
        }
        f->charge=0;
    }
    if(f->t==BOSS&&f->stage==2)memset(f->foe,0,sizeof f->foe);
    traffic(f);
    if(boss(f)){
        int n=f->t-BOSS;
        if(n>85&&n%(f->core[0]||f->core[1]?81:57)==0){
            float x,y;node(f,2,&x,&y);
            attack(f,x,y,0);
            if(n%2)attack(f,x,y,n%4==1?62:-62);
        }
    }
    for(int i=0;i<BOLTS;i++){
        Bolt *b=f->bolt+i;
        if(b->life && --b->life==0 && distance2(b->tx-ship_x(f),b->ty-ship_y(f))<29*29)hit(f);
    }
    if(!f->shield)return FAIL;
    engage(f);
    if(f->stage<2&&f->t==SECTOR){
        int kills=f->destroyed;
        int hp=(int)clip(f->shield+1,1,6);
        begin_flight(f,f->stage+1,f->score+1000);
        f->shield=hp;f->destroyed=kills;f->event=1<<ARC;
    }
    if(f->stage==2 && f->t>=LIMIT && !f->finish)return FAIL;
    return FLY;
}

/* Four deterministic sections of the same game, sampled independently of the clock. */
void replay_pose(Flight *f,int index)
{
    int s=index/STEP,i=index%STEP;
    begin_flight(f,s<3?s:2,4200);
    f->t=(s==3?BOSS+152:340)+2*i;
    f->x=320+142*sinf(i*.053f);
    f->y=135+48*cosf(i*.076f);
    f->dx=5.1f*cosf(i*.053f);f->dy=-2*sinf(i*.076f);
    int count=s==3?2:4+s;
    for(int j=0;j<count;j++){
        spawn(f,j%3?SCOUT:WARDEN,2+3*j);
        f->foe[j].age=(i*2+37*j)%196;
    }
    traffic(f);
    if(s==3)for(int j=0;j<7;j++){
        attack(f,237+j*26,110,(j-3)*45);
        f->bolt[j].life=10+(i+11*j)%48;
    }
    if(i%20<12)sparks(f,260,116,22);
    for(int j=0;j<SPARKS;j++){
        f->spark[j].x+=f->spark[j].dx*(i%20);
        f->spark[j].y+=f->spark[j].dy*(i%20);
    }
    engage(f);
}
