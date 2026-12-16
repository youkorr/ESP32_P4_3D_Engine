/* Vesper - Retour sur Nox. One deterministic 60 Hz simulation for all builds. */
#pragma once
#include "e3d.h"
#include <math.h>
#include <string.h>
enum { W=640, H=360, F=354, TICK=60, SECTOR=1680, BOSS=900, LIMIT=4200,
       FOES=8, BOLTS=26, SPARKS=72, STAGES=4, MODES=3, STEP=90, PRE=8,
       PASS=(STEP+PRE)*STAGES, SAMPLES=STEP*STAGES*2, RUN=PASS*MODES*2 };
enum { HOME, FLY, PAUSE, FAIL, WIN, TEST, RESULT };
enum { ARC, SHOT, SLAM, HURT, CHIME, NOVA, SFX };
enum { SCOUT, WARDEN, MINE, CELL };
typedef struct {
    int hp, kind, age, seed, blink;
    float x,y,z,bank;
} Foe;
typedef struct { int life, duration; float x,y,tx,ty; } Bolt;
typedef struct { int life; float x,y,dx,dy; } Spark;
typedef struct {
    int stage,t,shield,score,streak,destroyed,charge,hurt,pulse,invul,combo;
    int lock,beam,finish,core[3],flash[3],event,bonus;
    float x,y,dx,dy,aimx,aimy,hitx,hity;
    Foe foe[FOES];
    Bolt bolt[BOLTS];
    Spark spark[SPARKS];
    unsigned rand;
} Flight;
typedef struct {
    float x,y;
    bool absolute, burst;
} Stick;
static inline float clip(float x,float a,float b){return x<a?a:x>b?b:x;}
static inline float distance2(float x,float y){return x*x+y*y;}
static inline bool boss(const Flight *f){return f->stage==2 && f->t>=BOSS && !f->finish;}
static inline float ship_x(const Flight *f){return 320+(f->x-320)*.81f;}
static inline float ship_y(const Flight *f){return 260+(f->y-142)*.68f;}
static inline int total_hp(const Flight *f){return f->core[0]+f->core[1]+f->core[2];}
void begin_flight(Flight *f,int stage,int score);
int fly(Flight *f,Stick in);
void node(const Flight *f,int i,float *x,float *y);
void replay_pose(Flight *f,int index);
typedef struct {uint16_t *p; int pitch;} Frame;
typedef struct {
    e3d_mesh *craft,*drone,*heavy,*rock,*spire,*block,*spire_lod,*arc,*hive,*cell,*mine,*pad,*gun,*flame;
} Models;
typedef struct {
    int n,us[SAMPLES],slow,peak;
    int64_t wall,geo,rast,show,lock;
    unsigned dma;
} Row;
typedef struct {
    int at, errors, checks, threads, rev, tile;
    unsigned hash[STAGES];
    Row row[MODES];
} Trial;
typedef struct {
    Flight f;
    int screen,mode,tick,score0,best,fps,scale,show_info,last_mode;
    int64_t acc;
    Trial lab;
} Game;
