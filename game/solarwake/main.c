/* Solar Wake. A plays, X measures, B goes back. No private Launcher APIs. */
#include "papp/papp.h"
#include "scene.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

PAPP_MANIFEST(.id="youkorr.solarwake", .name="Solar Wake", .version=PAPP_APP_VERSION,
              .main_stack=16384);

enum { TITLE, PLAY, END, PROBE, BENCH, REPORT };
enum { WHITE=0xfffe, GOLD=0xfe66, ICE=0x5fdf, INK=0x10a7, PINK=0xfaad };
enum { BASE, FAST, RAW, GEO, FULL, RAW3, MODES };
enum { STAGES=3, STEP=60, PREP=6, N=STEP*STAGES, PASS=(STEP+PREP)*STAGES,
       BLOCKS=2*MODES, CHECKS=(BLOCKS-1)*STAGES, SETTLE=8, BURST=48 };
static const int order[BLOCKS]={BASE,FAST,RAW,GEO,FULL,RAW3,RAW3,FULL,GEO,RAW,FAST,BASE};
static const char *const names[MODES]={"A BASE","B FAST","C RAW2","D GEO","E V0.3","F RAW3"};

static bool offscreen(int mode) { return mode==RAW || mode==RAW3; }

typedef struct {
    int count, geo, raster, lock, present, cpu_tri, copy, bg, slow;
    int64_t wall;
    int time[2*N];
    size_t min_dma;
} Sample;

typedef struct {
    int block, frame;
    int64_t since;
    Sample sample[MODES];
    unsigned hashes[STAGES], mismatches;
} Bench;

typedef struct {
    uint16_t *px;
    int pitch;
} Canvas;

static void box(Canvas c, int x, int y, int w, int h, uint16_t color)
{
    for (int j=y; j<y+h; j++)
        for (int i=x; i<x+w; i++)
            c.px[j*c.pitch+i]=color;
}

static void label(Canvas c, int x, int y, const char *s, int color, int size)
{
    if (x < 0) x=(W-(int)strlen(s)*6*size+size)/2;
    e3d_text(c.px,c.pitch,W,H,x+1,y+2,s,INK,size);
    e3d_text(c.px,c.pitch,W,H,x,y,s,color,size);
}

static void controls(Canvas c, const char *left, const char *right)
{
    box(c,94,307,216,40,INK);
    box(c,330,307,216,40,INK);
    box(c,94,307,216,3,ICE);
    box(c,330,307,216,3,GOLD);
    label(c,203-6*(int)strlen(left),321,left,ICE,2);
    label(c,439-6*(int)strlen(right),321,right,GOLD,2);
}

static int rate10(int n, int64_t us)
{
    return us > 0 ? (int)((10000000LL*n+us/2)/us) : 0;
}

static void record(Sample *a, const e3d_stats *st, int lock, int present, size_t dma)
{
    if (!a->count || dma < a->min_dma) a->min_dma=dma;
    a->geo+=st->t_geom_us;
    a->raster+=st->t_raster_us;
    a->cpu_tri+=st->t_tris_us;
    a->bg+=st->t_bg_us;
    a->copy+=st->t_copy_us;
    a->time[a->count++]=st->t_geom_us+st->t_raster_us;
    a->lock+=lock;
    a->present+=present;
}

static int compare_time(const void *p, const void *q)
{
    int a=*(const int *)p,b=*(const int *)q;
    return (a>b)-(a<b);
}

/* Only displayed modes can win. Prefer 0.2 on close results. */
static int select_play(const Bench *b)
{
    if (b->mismatches) return BASE;
    int best=FAST;
    for (int k=0;k<MODES;k++) {
        if (offscreen(k)) continue;
        const Sample *s=&b->sample[k], *ref=&b->sample[best];
        if (s->wall*100 < ref->wall*99 ||
            (s->wall<=ref->wall && s->slow<ref->slow)) best=k;
    }
    return best;
}

static int results(Bench *b)
{
    for (int k=0; k<MODES; k++) {
        Sample *a=&b->sample[k];
        int n=a->count, fps=rate10(n,a->wall);
        qsort(a->time,n,sizeof(int),compare_time);
        papp_log("SW %c n=%d fps=%d.%d geom=%d raster=%d render_p95=%d lock=%d present=%d "
                 "cpu_tris=%d cpu_copy=%d cpu_bg=%d us min_dma=%u B slow=%d\n",'A'+k,n,fps/10,fps%10,
                 a->geo/n,a->raster/n,a->time[n*95/100-1],a->lock/n,a->present/n,a->cpu_tri/n,
                 a->copy/n,a->bg/n,(unsigned)a->min_dma,a->slow);
    }
    papp_log("SW sampled frame hash mismatches=%u/%d\n",b->mismatches,CHECKS);
    int play=select_play(b);
    papp_log("SW selected %s\n",names[play]);
    return play;
}

static unsigned image_hash(Canvas c)
{
    unsigned h=2166136261u;
    for (int y=0; y<H; y++)
        for (int x=0; x<W; x++) h=(h^c.px[y*c.pitch+x])*16777619u;
    return h;
}

static const char *kernel(const e3d_stats *st)
{
    return !strncmp(st->kernel,"PIE",3) ? "PIE" : !strncmp(st->kernel,"xespv",5) ? "XESPV" : "C";
}

static void report(Canvas c, const Bench *b, const e3d_stats *st, int rev, int sdk, int probe, int play)
{
    char line[80];
    box(c,10,5,620,291,INK);
    box(c,10,5,620,3,ICE);
    label(c,-1,15,"SOLAR WAKE 0.3 / 640X360",WHITE,3);
    snprintf(line,sizeof line,"P4 %d %s %dT   DISPLAY %d.%d FPS   SDK %d HZ",
             rev,kernel(st),st->threads,probe/10,probe%10,sdk);
    label(c,-1,44,line,GOLD,2);
    label(c,27,69,"MODE     FPS   GEO   RAST    P95   SHOW SLOW  DMA",WHITE,2);
    for (int k=0; k<MODES; k++) {
        const Sample *a=&b->sample[k];
        int n=a->count, fps=rate10(n,a->wall);
        char show[16]="--";
        if (!offscreen(k)) snprintf(show,sizeof show,"%d",a->present/n);
        snprintf(line,sizeof line,"%-6s %3d.%d %5d %6d %6d %6s %4d %3uK",names[k],fps/10,
            fps%10,a->geo/n,a->raster/n,a->time[95*n/100-1],show,a->slow,(unsigned)(a->min_dma/1024));
        if (k==play) box(c,17,88+21*k,606,20,0x196b);
        label(c,27,91+21*k,line,k==play ? ICE : offscreen(k) ? GOLD : WHITE,2);
    }
    const Sample *f=&b->sample[FAST], *v=&b->sample[FULL];
    box(c,25,219,590,1,ICE);
    label(c,27,227,"CPU US",WHITE,2);
    label(c,154,227,"B BG/TRI/COPY",WHITE,2);
    label(c,406,227,"E BG/TRI/COPY",WHITE,2);
    snprintf(line,sizeof line,"%d/%d/%d",f->bg/f->count,f->cpu_tri/f->count,f->copy/f->count);
    label(c,231-6*(int)strlen(line),247,line,GOLD,2);
    snprintf(line,sizeof line,"%d/%d/%d",v->bg/v->count,v->cpu_tri/v->count,v->copy/v->count);
    label(c,483-6*(int)strlen(line),247,line,GOLD,2);
    snprintf(line,sizeof line,"%u/%d MATCH   %d FRAMES   US   TILE EXT %d",
             CHECKS-b->mismatches,CHECKS,2*N,st->tile_bufs_psram);
    label(c,-1,273,line,b->mismatches ? PINK : ICE,2);
    snprintf(line,sizeof line,"A  PLAY %c",'A'+play);
    controls(c,line,"X  RETEST");
}

/* Prime both buffers, then change just a progress bar. No scene rendering. */
static void probe_hud(Canvas c, int frame)
{
    if (frame<2) {
        box(c,0,0,W,H,INK);
        label(c,-1,123,"DISPLAY TEST",WHITE,4);
        label(c,-1,177,"MEASURING PRESENT RATE",ICE,2);
        box(c,96,214,448,6,0x316f);
        label(c,W-39,10,"BACK",WHITE,1);
    }
    box(c,96,214,448*(frame+1)/(SETTLE+BURST),6,GOLD);
}

static void test_hud(Canvas c, int mode, int block, int stage, int pos)
{
    char line[72];
    box(c,0,0,W,34,INK);
    snprintf(line,sizeof line,"TEST %d/%d   %s   STAGE %d/%d",block+1,BLOCKS,names[mode],stage+1,STAGES);
    label(c,-1,9,line,WHITE,2);
    box(c,0,32,W*(pos+1)/(PREP+STEP),2,mode==BASE?GOLD:ICE);
    if (offscreen(mode) && !pos) {
        box(c,77,133,486,83,INK);
        label(c,-1,147,"RENDERING OFFSCREEN",GOLD,3);
        label(c,-1,186,"PICTURE PAUSED DURING THIS TEST",WHITE,2);
    }
}

static void play_hud(Canvas c, const Run *r)
{
    char line[64];
    box(c,0,0,W,36,INK);
    snprintf(line,sizeof line,"GATE %02d/24    X%02d    %06d    LIFE %d",r->passed,r->chain,r->score,r->lives);
    label(c,-1,10,line,WHITE,2);
    box(c,0,34,W*r->passed/GATES,2,ICE);
    if (r->flash>0) label(c,-1,76,r->chain?"PERFECT":"IMPACT",r->chain?GOLD:PINK,3);
}

/* Entering BENCH locks resolution, models and shading for every pass. */
int main(int argc, char **argv)
{
    papp_disp_info_t di={0};
    papp_disp_info(&di);
    int rev=papp_chip_rev();
    papp_surface_cfg_t cfg={.width=W,.height=H,.format=PAPP_PIXFMT_RGB565,
                            .scale=PAPP_SCALE_FIT_ASPECT,.buffers=2};
    papp_surface_t *surf=papp_disp_surface_create(&cfg);
    if (!surf) { papp_log("SW cannot create surface\n"); return 1; }
    size_t caps=PAPP_MEM_FAST|PAPP_MEM_DMA;
    int workers=papp_mem_free_size(caps) < 64*1024 ? 1 : 2;
    int state=TITLE, after=BENCH, rc=1, play=FAST;
    int probe=0, probe_frame=0;
    int64_t probe_start=0;
    bool once=false;
    for (int i=1;i<argc;i++) {
        if (!strcmp(argv[i],"bench")) { state=PROBE; once=true; }
        if (!strcmp(argv[i],"single")) workers=1;
    }
    e3d_t *e=e3d_create(W,H,workers);
    Scene scene={0};
    if (!e || !scene_init(&scene,e)) { papp_log("SW scene allocation failed\n"); goto done; }
    papp_log("SW %s rev=%d display=%ux%u %uHz\n",papp_board_id(),rev,
             (unsigned)di.width,(unsigned)di.height,(unsigned)di.refresh_hz);
    static Bench b;
    memset(&b,0,sizeof b);
    Run run={.lives=3};
    e3d2_profile profile=e3d2_init(di.refresh_hz);
    uint32_t prev=0;
    bool touching=false, hud=true;
    int64_t last=papp_time_us(), epoch=last;
    int frames=0, sum=0, fps=0, show=0;
    int tick=0;
    rc=0;
    while (!papp_exit_requested()) {
        int64_t start=papp_time_us();
        float dt=(start-last)*1e-6f;
        if (dt>.08f) dt=.08f;
        last=start;
        papp_gamepad_t pad={0};
        if (!papp_input_gamepad(0,&pad)) pad=(papp_gamepad_t){0};
        uint32_t hit=pad.buttons & ~prev;
        prev=pad.buttons;
        papp_touch_point_t t={0};
        bool down=papp_disp_touch(surf,&t,1)>0;
        bool tap=down && !touching;
        touching=down;
        bool back=(hit&PAPP_BTN_B) || (tap && t.y<48 && t.x>W-64);
        if (back) {
            if (state==TITLE || once) break;
            state=TITLE;
            e3d_set_render_scale(e,100);
        } else if (state==TITLE || state==END || state==REPORT) {
            bool test=(hit&PAPP_BTN_X) || (tap && t.y>=295 && t.x>=W/2);
            if (test || (hit&(PAPP_BTN_A|PAPP_BTN_START)) || (tap && t.y>=295)) {
                after=test ? BENCH : PLAY;
                state=PROBE;
                probe_frame=0;
                memset(&b,0,sizeof b);
                e3d_set_render_scale(e,100);
            }
        } else if (state==PLAY) {
            if (hit&PAPP_BTN_Y || (tap && t.y<48)) hud=!hud;
            float target=0;
            if (pad.buttons&PAPP_BTN_LEFT || pad.lx < -9500) target=-1;
            if (pad.buttons&PAPP_BTN_RIGHT || pad.lx > 9500) target=1;
            if (down && t.y>=48) target=t.x<W/3 ? -1 : t.x>=2*W/3 ? 1 : 0;
            advance(&run,target,dt);
            if (!run.lives || run.passed==GATES) state=END;
        }

        bool bench=state==BENCH;
        int mode=bench ? order[b.block] : play;
        int stage=b.frame/(PREP+STEP), pos=b.frame%(PREP+STEP);
        Canvas c={0};
        int64_t locking=papp_time_us();
        c.px=papp_disp_lock(surf,&c.pitch);
        int lock=(int)(papp_time_us()-locking);
        if (!c.px || c.pitch<W) { papp_log("SW lock failed\n"); rc=2; break; }
        if (state==PROBE) {
            probe_hud(c,probe_frame);
            if (papp_disp_present(surf)!=0) { rc=3; break; }
            int64_t now=papp_time_us();
            if (++probe_frame==SETTLE) probe_start=now;
            if (probe_frame==SETTLE+BURST) {
                probe=rate10(BURST,now-probe_start);
                profile=e3d2_calibrate(di.refresh_hz,probe);
                papp_log("SW display_only=%d.%d fps SDK=%u Hz play_budget=%d us\n",
                         probe/10,probe%10,(unsigned)di.refresh_hz,profile.budget_us);
                state=after;
                run=(Run){.lives=3};
                last=epoch=now;
                frames=sum=fps=show=0;
            }
            continue;
        }
        Run pose=run;
        if (bench) pose=replay(stage*STEP+(pos<PREP ? 17 : pos-PREP));
        if (state==TITLE || state==REPORT) pose=replay(0);
        e3d_params_get(e)->fast_unlit=mode==GEO || mode==FULL || mode==RAW3;
        e3d_params_get(e)->fast_bands=mode==FULL || mode==RAW3;
        e3d_begin(e,c.px,c.pitch);
        scene_draw(&scene,e,&pose,mode!=BASE);
        e3d_end(e);
        const e3d_stats *st=e3d_get_stats(e);
        if (tick++==0)
            papp_log("SW kernel=%s workers=%d tile_ext=%d\n",st->kernel,st->threads,st->tile_bufs_psram);
        char line[80];
        if (bench) {
            if (pos==0) {
                unsigned h=image_hash(c);
                if (!b.block) b.hashes[stage]=h;
                else if (b.hashes[stage]!=h) b.mismatches++;
            }
            test_hud(c,mode,b.block,stage,pos);
        } else if (state==REPORT) {
            report(c,&b,st,rev,di.refresh_hz,probe,play);
        } else if (state==TITLE || state==END) {
            if (state==TITLE) {
                label(c,12,10,"V0.3",ICE,1);
                label(c,-1,27,"SOLAR WAKE",WHITE,6);
                label(c,-1,81,"FLY THROUGH GOLD / DODGE RED",GOLD,2);
            } else {
                label(c,-1,32,run.lives?"FINISH":"OUT OF POWER",WHITE,5);
                snprintf(line,sizeof line,"SCORE %06d   GATES %02d/24",run.score,run.passed);
                label(c,-1,84,line,GOLD,2);
            }
            controls(c,"A  PLAY","X  TEST");
        } else {
            play_hud(c,&run);
            if (hud) {
                box(c,0,323,W,37,INK);
                snprintf(line,sizeof line,"%d FPS  %d%%  %s  %dT  DMA %uK",fps,profile.scale,kernel(st),st->threads,
                         (unsigned)(papp_mem_free_size(caps)/1024));
                label(c,-1,326,line,ICE,2);
                snprintf(line,sizeof line,"GEOM %d  RASTER %d  SHOW %d US  SRAM %uK",st->t_geom_us,
                         st->t_raster_us,show,(unsigned)(papp_mem_free_size(PAPP_MEM_FAST)/1024));
                label(c,-1,344,line,WHITE,2);
            }
        }
        label(c,W-39,10,state==TITLE?"EXIT":"BACK",WHITE,1);
        /* RAW reuses the unsubmitted back buffer. Only send the stage banner,
         * then leave five unmeasured frames for previous display work to end. */
        bool submit=!offscreen(mode) || pos==0;
        int64_t before=papp_time_us();
        if (submit && papp_disp_present(surf)!=0) { papp_log("SW present failed\n"); rc=3; break; }
        int64_t end=papp_time_us();
        show=submit ? (int)(end-before) : 0;
        if (bench) {
            if (pos==PREP) b.since=start;
            if (pos>=PREP) {
                Sample *s=&b.sample[mode];
                record(s,st,lock,show,papp_mem_free_size(caps));
                /* Long iterations relative to the measured presentation cadence.
                 * This is a timing proxy, not a count of physical panel flips. */
                if ((end-start)*probe>15000000LL) s->slow++;
            }
            if (pos==STEP+PREP-1) b.sample[mode].wall+=end-b.since;
            if (++b.frame==PASS) {
                b.frame=0;
                if (++b.block==BLOCKS) {
                    play=results(&b);
                    if (once) break;
                    state=REPORT;
                }
            }
        } else if (state==PLAY) {
            frames++;
            sum+=st->t_geom_us+st->t_raster_us;
            if (end-epoch>=1000000) {
                fps=(int)(frames*1000000LL/(end-epoch));
                int scale=e3d2_update(&profile,sum/frames);
                if (scale!=e3d_render_scale(e)) e3d_set_render_scale(e,scale);
                epoch=end;
                frames=sum=0;
            }
        } else papp_delay_ms(24);
    }
done:
    e3d_destroy(e);
    scene_free(&scene);
    if (surf) papp_disp_surface_destroy(surf);
    return rc;
}
