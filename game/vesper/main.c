#include "flight.h"
#include <stdio.h>
#include <stdlib.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#elif !defined(PREVIEW)
#include "papp/papp.h"
PAPP_MANIFEST(.id="youkorr.vesper",.name="Vesper",.version=PAPP_APP_VERSION,.main_stack=16384);
#endif
extern const uint16_t plate[3][H][W];
static Game g;
static e3d_t *e;
static Frame c;
static e3d_mesh *jet,*tower,*enemy,*gem,*rock;
static const char *names[]={"ORBITE","TEMPETE","NOX","TITAN"};
typedef struct {float x,y,z;} V;
#define P(a,b,d) ((V){a,b,d})
static V v[960];
static unsigned col[320];
static int n;
static void tri(V a,V b,V d,unsigned rgb){
 v[n*3]=a;v[n*3+1]=b;v[n*3+2]=d;col[n++]=rgb;
}
static void quad(V a,V b,V d,V h,unsigned rgb){tri(a,b,d,rgb);tri(a,d,h,rgb);}
static e3d_mesh *finish(void){
 e3d_mesh *m=e3d_mesh_create(n*3,n);
 if(!m)return NULL;
 memcpy(m->pos,v,n*3*sizeof(V));
 for(int i=0;i<n;i++)m->tris[i]=(e3d_tri){.v={3*i,3*i+1,3*i+2},.r=col[i]>>16,.g=col[i]>>8,.b=col[i]};
 e3d_mesh_finish(m,42);n=0;return m;
}
static e3d_mesh *ship(int bad){
 for(int s=-1;s<=1;s+=2){
 V a=P(2.6,0,0),b=P(-1,.22,.46*s),d=P(-1.5,0,2.1*s),h=P(-.8,.46,0);
 tri(a,b,d,bad?0xc82754:0xe9f9ff);tri(a,b,h,bad?0x73205c:0x84b7dd);
 tri(a,d,P(-.5,0,1.9*s),bad?0xff9270:0x4974ad);
 tri(b,d,P(-1.45,-.18,.4*s),0x293259);
 tri(b,h,P(-1.4,-.18,0),0x193655);
 quad(b,P(-1.45,-.18,.4*s),P(-1.4,-.18,0),h,0x263967);tri(b,P(-1.45,-.18,.4*s),P(-1.4,-.33,0),0x526692);
 tri(P(1.7,.19,0),P(-.2,.53,0),P(-.6,.38,.31*s),bad?0xffda73:0x13dbee);
 quad(P(-1.25,.1,1.5*s),P(-1.5,0,2.1*s),P(-1.7,.59,2*s),P(-1.54,.59,1.84*s),bad?0xff3060:0xff7535);
 tri(P(-1.35,.09,1.43*s),P(1.75,.057,.37*s),P(-1.23,.14,1.07*s),bad?0xffaf35:0xff612f);
 quad(P(-1.58,-.16,.33*s),P(-1.58,.22,.33*s),P(-1.58,.14,1*s),P(-1.58,-.16,1*s),0x13182c);
 quad(P(-1.6,-.1,.4*s),P(-1.6,.14,.4*s),P(-1.6,.1,.93*s),P(-1.6,-.1,.93*s),bad?0xff2746:0x00bfff);
 tri(P(-1.62,.02,.44*s),P(-1.62,.04,.89*s),P(-2.2,-.08,.64*s),bad?0xffdf7c:0xc9ffff);
 }
 return finish();
}
static int init(int threads){
 e=e3d_create(W,H,threads);if(!e)return 0;
 e3d_set_focal(e,F);e3d_params_get(e)->shadows=false;
 jet=ship(0);enemy=ship(1);
 for(int i=0;i<8;i++){
 float a=i*.785398f,b=a+.785398f;
 float levels[]={-12,3,3.2,5,5.3,6,9};
 float radius[]={2,1.6,1.6,1.6,2,1,.04};
 for(int j=0;j<6;j++){
 float y=levels[j],z=levels[j+1],r=radius[j],u=radius[j+1];
 quad(P(cosf(a)*r,y,sinf(a)*r),P(cosf(b)*r,y,sinf(b)*r),P(cosf(b)*u,z,sinf(b)*u),P(cosf(a)*u,z,sinf(a)*u),
 j==1?0x5ffcff:j==3?0xff4a87:0x161636+0x080811*(i%4));
 }
 }
 for(int j=0;j<12;j++){
 float y=-10+j;
 quad(P(-1.96,y,-.55),P(-1.96,y,.55),P(-1.96,y+.12,.55),P(-1.96,y+.12,-.55),j%3?0x49badb:0xff9542);
 }
 tower=finish();
 for(int i=0;i<6;i++)for(int s=-1;s<=1;s+=2)
 tri(P(0,1.4*s,0),P(cosf(i*1.0472),0,sinf(i*1.0472)),P(cosf((i+1)*1.0472),0,sinf((i+1)*1.0472)),0x302958+i*0x090908);
 rock=finish();gem=e3d_mesh_sphere(1,10,6,255,255,255);
 g.mode=2;begin_flight(&g.f,0,0);return jet&&enemy&&tower&&gem&&rock;
}
static void obj(e3d_mesh *m,float z,float x,float y,float scale,float bank,float pitch,int color){
 e3d_object o;e3d_object_init(&o,m);o.flags=E3D_DOUBLE_SIDED|E3D_UNLIT|E3D_FLAT;o.color=color;
 e3d_rotate(&o.m,bank,0,pitch);
 for(int i=0;i<3;i++)for(int j=0;j<3;j++)o.m.m[i][j]*=scale;
 o.m.m[0][3]=z;o.m.m[1][3]=(180-y)*z/F;o.m.m[2][3]=(x-320)*z/F;e3d_draw(e,&o);
}
#define ICE 0x4fff
#define SUN 0xfda5
#define RED 0xf94a
#define DARK 0x0885
#define WHITE 65535
static void box(int x,int y,int w,int h,int k){
 for(int j=y<0?0:y;j<y+h&&j<H;j++)for(int i=x<0?0:x;i<x+w&&i<W;i++)c.p[j*c.pitch+i]=k;
}
static void text(int x,int y,const char *s,int k,int size){
 if(x<0)x=(640-(int)strlen(s)*6*size)/2;
 e3d_text(c.p,c.pitch,W,H,x+1,y+2,s,DARK,size);e3d_text(c.p,c.pitch,W,H,x,y,s,k,size);
}
static void ring(int x,int y,int r,int k){
 for(int i=0;i<32;i++)box(x+r*cosf(.19635f*i)-1,y+r*sinf(.19635f*i)-1,3,3,k);
}
static void draw(void){
 Flight *f=&g.f;int t=f->t,home=g.screen==HOME;
 e3d_params_get(e)->projected_color=g.mode>0;e3d_params_get(e)->fast_bands=g.mode==2;
 e3d_set_background(e,&plate[f->stage][0][0]);
 e3d_begin(e,c.p,c.pitch);
 for(int i=0;i<16;i++)for(int s=-1;s<=1;s+=2){
 float z=12+i*10-(t%40)*.25f;
 int j=i+t/40+(s+1)*7;
 float x=320+(s*(10+j*17%20)-(f->x-320)*.018f)*F/z;
 float y=175+(6-j*13%9)*F/z;
 if(!f->stage)obj(rock,z,x,180+(j*17%34-15)*F/z,1+j%4,t*.45f+j,12*j,-1);
 else obj(tower,z,x,y+(f->stage==1?clip(18-t*.011f,0,18)*F/z:0),.55f+(j*17%11)*.12f,0,0,-1);
 }
 for(int i=0;i<FOES;i++){
 Foe *p=&f->foe[i];if(!p->hp)continue;
 obj(p->kind>=MINE?rock:enemy,p->z,p->x,p->y,p->kind==WARDEN?1.52:1,p->bank,12,p->blink?0xffffff:p->kind==MINE?0xff2444:p->kind==CELL?0x21ffb1:-1);
 }
 if(boss(f)){
 float x,y;node(f,2,&x,&y);
 obj(enemy,29,x,y-7,6,7*sinf((t-BOSS)*.017f),15,-1);
 for(int i=0;i<3;i++)if(f->core[i]){
 node(f,i,&x,&y);obj(gem,16,x,y,.83,0,0,f->flash[i]?0xffffff:i==2&&(f->core[0]||f->core[1])?0x493472:0xff8837);
 }}
 float sx=ship_x(f),sy=ship_y(f);
 if(home)obj(jet,8.6,365,202+5*sinf(t*.03f),1.21,-11,19,-1);
 else obj(jet,13+f->finish*.18f,sx,sy-f->finish*.35f,1,f->dx*4,16-f->dy,f->hurt?0xff9055:-1);
 e3d_end(e);
 if(home)return;
 for(int i=0;i<FOES;i++){
 Foe *p=&f->foe[i];if(!p->hp)continue;
 if(p->kind==CELL)text(p->x-6,p->y-7,"+",WHITE,2);
 if(p->kind==MINE)ring(p->x,p->y,17,RED);
 }
 if(boss(f))for(int i=0;i<3;i++)if(f->core[i]&&(i<2||(!f->core[0]&&!f->core[1]))){
 float x,y;node(f,i,&x,&y);ring(x,y,21,SUN);box(x-18,y-1,36,3,WHITE);}
 for(int i=0;i<BOLTS;i++){
 Bolt *b=f->bolt+i;if(!b->life)continue;
 float a=(float)b->life/b->duration;
 int x=b->tx+(b->x-b->tx)*a,y=b->ty+(b->y-b->ty)*a;
 ring(b->tx,b->ty,12+22*a,RED);box(x-6,y-6,13,13,RED);box(x-3,y-3,7,7,WHITE);}
 if(f->beam)for(int s=-1;s<=1;s+=2)for(int i=0;i<140;i++){
 float a=i/140.f;box(f->hitx+(sx+s*42-f->hitx)*a,f->hity+(sy-5-f->hity)*a,2,3,ICE);}
 for(int i=0;i<SPARKS;i++){Spark *p=f->spark+i;if(p->life)box(p->x,p->y,4,3,i%2?SUN:WHITE);}
 if(f->pulse)ring(sx,sy,(30-f->pulse)*10,ICE);
 if(f->finish)return;
 if(f->invul)ring(sx,sy,45,ICE);
 if(f->lock>=0)ring(f->aimx,f->aimy,24,SUN);
 for(int s=-1;s<=1;s+=2){box(f->x+s*14-4,f->y,9,2,ICE);box(f->x,f->y+s*14-4,2,9,ICE);}
 box(f->x-1,f->y-1,3,3,WHITE);
}
static char line[100];
static void hud(void){
 Flight *f=&g.f;
 if(g.screen==FLY){
 for(int i=0;i<6;i++)box(15+i*19,15,16,8,i<f->shield?ICE:DARK);
 snprintf(line,sizeof line,"%s   %06d  X%d",names[boss(f)?3:f->stage],f->score,f->streak);
 text(-1,13,line,WHITE,2);text(555,13,"PAUSE",WHITE,2);
 box(10,322,114,30,DARK);box(10,322,f->charge*114/100,3,ICE);text(19,331,"A  NOVA",f->charge==100?ICE:WHITE,2);
 snprintf(line,sizeof line,"%c %d FPS",'A'+g.mode,g.fps);text(526,337,line,WHITE,2);
 if(boss(f)){box(183,38,274,6,DARK);box(184,39,total_hp(f)*4,4,RED);
 snprintf(line,sizeof line,"%d S",(LIMIT-f->t)/60);text(478,34,line,SUN,2);}
 if(f->finish)text(-1,69,"NOX LIBEREE",ICE,3);
 else if(f->t<126)text(-1,59,f->stage==0?"VISE POUR TIRER":f->stage==1?"EVITE LES CERCLES ROUGES":"LA CITADELLE",SUN,2);
 else if(f->bonus)text(-1,59,"BOUCLIER +",ICE,2);
 return;}
 if(g.screen==TEST){
 snprintf(line,sizeof line,"TEST %c   %s   %d / 6",'A'+g.mode,names[g.lab.at%PASS/(STEP+PRE)],1+g.lab.at/PASS);
 text(-1,15,line,WHITE,2);box(0,357,640*g.lab.at/RUN,3,ICE);text(573,12,"STOP",SUN,2);return;}
 if(g.screen==RESULT){
 box(18,30,604,245,DARK);text(-1,48,"VESPER / 640X360",ICE,3);
 text(43,96,"MODE    FPS    GEO   RAST   SHOW    P95   DMA",SUN,2);
 for(int i=0;i<3;i++){
 Row *r=g.lab.row+i;int rate=10000000LL*r->n/r->wall;
 snprintf(line,sizeof line,"%s %3d.%d %6d %6d %6d %6d %4uK",i==0?"A REF":i==1?"B PR ":"C LAB",rate/10,rate%10,(int)(r->geo/r->n),(int)(r->rast/r->n),(int)(r->show/r->n),r->us[r->n*95/100-1],r->dma/1024);
 text(43,125+26*i,line,WHITE,2);}
 snprintf(line,sizeof line,"%d/20 MATCH   %d IMAGES   US",20-g.lab.errors,SAMPLES);
 text(-1,215,line,g.lab.errors?RED:ICE,2);text(-1,243,"P95 BOUCLE  /  Y MODE",WHITE,2);
 }else if(g.screen==HOME){
 text(25,34,"01   /   ESCADRILLE ASTRALE",ICE,1);
 text(25,59,"VESPER",WHITE,8);text(28,130,"RETOUR SUR NOX",SUN,3);text(574,12,"EXIT",WHITE,2);
 }else{
 box(70,50,500,130,DARK);
 text(-1,72,g.screen==PAUSE?"PAUSE":g.screen==WIN?"NOX LIBEREE":"SIGNAL PERDU",WHITE,4);
 snprintf(line,sizeof line,"%06d PTS   /   %s",f->score,names[f->stage]);text(-1,126,line,SUN,2);
 text(-1,152,"B   MENU",ICE,2);}
 for(int i=0;i<3;i++){box(22+i*201,296,189,46,DARK);box(22+i*201,296,189,3,i==1?SUN:ICE);}
 text(42,313,g.screen==PAUSE?"A  REPRENDRE":g.screen==FAIL?"A  REESSAYER":"A  DECOLLER",WHITE,2);
 text(260,313,"X  TEST",SUN,2);snprintf(line,sizeof line,"Y  MODE %c",'A'+g.mode);text(448,313,line,ICE,2);
}
static int cmp(const void *p,const void *q){return *(const int*)p-*(const int*)q;}
static int step(int dt,float x,float y,int press,int down,int tx,int ty){
 Flight *f=&g.f;Trial *b=&g.lab;
 g.tick++;
 if(press&16){
 if(g.screen==HOME)return 0;
 if(g.screen==TEST)g.mode=g.last_mode;
 g.screen=g.screen==FLY?PAUSE:HOME;
 if(g.screen==HOME)begin_flight(f,0,0);
 }else if(g.screen==FLY){
 g.acc+=dt*60LL;
 if(press&1)g.show_info=1;
 while(g.acc>=1000000){
 g.acc-=1000000;
 int old=f->stage;
 g.screen=fly(f,(Stick){down?tx:x,down?(ty-50):y,down,g.show_info});
 g.show_info=0;if(old!=f->stage)g.score0=f->score;
 if(g.screen!=FLY)break;
 }
 }else if(g.screen!=TEST){
 if(press&4){g.last_mode=g.mode;memset(b,0,sizeof *b);g.screen=TEST;}
 else if(press&8)g.mode=(g.mode+1)%3;
 else if(press&1){
 if(g.screen==FAIL)begin_flight(f,f->stage,g.score0);
 else if(g.screen!=PAUSE){begin_flight(f,0,0);g.score0=0;}
 g.screen=FLY;g.acc=0;
 }}
 if(g.screen==TEST){
 int k=b->at/PASS;g.mode=k<3?k:5-k;
 int pos=b->at%(PRE+STEP);
 replay_pose(f,b->at%PASS/(PRE+STEP)*STEP+(pos<PRE?15:pos-PRE));
 }else if(g.screen==HOME)f->t=g.tick%3600;
 draw();
 if(g.screen==TEST&&b->at%(STEP+PRE)==0){
 unsigned h=1;for(int j=0;j<H;j++)for(int i=0;i<W;i++)h=h*33+c.p[j*c.pitch+i];
 int s=b->at%PASS/(STEP+PRE);if(b->at<PASS)b->hash[s]=h;else b->errors+=h!=b->hash[s];
 }
 hud();return 1;
}
static void stats(int elapsed,int show,unsigned dma){
 static int time,count;
 time+=elapsed;count++;if(time>=1000000){g.fps=count*1000000/time;time=count=0;}
 if(g.screen!=TEST)return;
 Trial *b=&g.lab;Row *r=b->row+g.mode;
 const e3d_stats *st=e3d_get_stats(e);
 if(b->at%(STEP+PRE)>=PRE){
 if(!r->n||dma<r->dma)r->dma=dma;
 r->us[r->n++]=elapsed;r->wall+=elapsed;r->show+=show;
 r->geo+=st->t_geom_us;r->rast+=st->t_raster_us;}
 if(++b->at==RUN){
 for(int i=0;i<3;i++)qsort(b->row[i].us,SAMPLES,sizeof(int),cmp);
 g.screen=RESULT;g.mode=b->errors?0:g.last_mode;}
}
static int touch(int tx,int ty){
 if(g.screen==FLY)return ty<48&&tx>520?16:tx<135&&ty>300?1:0;
 if(ty<52&&tx>520)return 16;
 return ty<280?0:tx<220?1:tx<420?4:8;
}
#if defined(PREVIEW)
int main(void){
 static uint16_t px[H*W];c=(Frame){px,W};if(!init(1))return 1;
 for(int k=-1;k<4;k++){
 if(k>=0){replay_pose(&g.f,k*STEP+39);g.screen=FLY;}
 draw();hud();fwrite(px,2,W*H,stdout);}
 return 0;}
#elif defined(__EMSCRIPTEN__)
static uint16_t px[H*W];
EMSCRIPTEN_KEEPALIVE int start(void){c=(Frame){px,W};return init(1);}
EMSCRIPTEN_KEEPALIVE uint16_t *frame(int dt,float x,float y,int p,int down,int tx,int ty){
 if(p&32)p|=touch(tx,ty);
 if(!step(dt,x,y,p,down,tx,ty))return NULL;
 stats(dt,0,0);return px;}
#else
int main(int argc,char **argv){
 papp_surface_cfg_t cfg={.width=W,.height=H,.format=PAPP_PIXFMT_RGB565,.scale=PAPP_SCALE_FIT_ASPECT,.buffers=2};
 papp_surface_t *surf=papp_disp_surface_create(&cfg);
 if(!surf)return 1;
 int rc=1;
 unsigned caps=PAPP_MEM_FAST|PAPP_MEM_DMA;
 if(init(papp_mem_free_size(caps)>65536?2:1)){
 int prev=0,held=0,ctrl=0;
 int64_t last=papp_time_us();
 while(!papp_exit_requested()){
 int64_t now=papp_time_us();int dt=clip(now-last,1,100000);last=now;
 papp_gamepad_t pad={0};papp_input_gamepad(0,&pad);
 int key=pad.buttons,hit=key&~prev;prev=key;
 int p=(hit&13)|((hit&(PAPP_BTN_B|PAPP_BTN_START))?16:0);
 papp_touch_point_t t={0};int down=papp_disp_touch(surf,&t,1)>0;
 if(!held&&down){ctrl=touch(t.x,t.y);p|=ctrl;}
 held=down;
 float x=pad.lx/32768.f,y=pad.ly/32768.f;
 if(fabsf(x)<.16f)x=0;
 if(fabsf(y)<.16f)y=0;
 if(key&PAPP_BTN_LEFT)x=-1;
 if(key&PAPP_BTN_RIGHT)x=1;
 if(key&PAPP_BTN_UP)y=-1;
 if(key&PAPP_BTN_DOWN)y=1;
 c.p=papp_disp_lock(surf,&c.pitch);
 if(!c.p||c.pitch<W)break;
 if(!step(dt,x,y,p,down&&!ctrl,t.x,t.y)){rc=0;break;}
 int64_t before=papp_time_us();
 if(papp_disp_present(surf))break;
 int64_t end=papp_time_us();
 stats(end-now,end-before,papp_mem_free_size(caps));
 if(g.screen!=TEST&&g.screen!=FLY)papp_delay_ms(20);
 }}
 e3d_destroy(e);
 e3d_mesh_free(jet);e3d_mesh_free(tower);e3d_mesh_free(enemy);e3d_mesh_free(gem);e3d_mesh_free(rock);
 papp_disp_surface_destroy(surf);return rc;}
#endif
