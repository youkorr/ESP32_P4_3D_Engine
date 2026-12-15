/* Solar Wake. A plays, X measures, B goes back. No private Launcher APIs. */
#include "papp/papp.h"
#include "scene.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

PAPP_MANIFEST(.id="youkorr.solarwake", .name="Solar Wake", .version=PAPP_APP_VERSION,
              .main_stack=16384);

enum { TITLE, PLAY, END, BENCH, REPORT };
enum { N=180, WARM=18, WHITE=0xfffe, GOLD=0xfe66, ICE=0x5fdf, INK=0x10a7, PINK=0xfaad };

typedef struct {
    int count, geo, raster, present, cpu_tri, copy;
    int64_t wall;
    int time[2*N];
    size_t min_dma;
} Sample;

typedef struct {
    int block, frame;
    Sample sample[2];
    unsigned hashes[3], mismatches;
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

static int fps10(const Sample *a)
{
    return a->wall > 0 ? (int)(10000000LL*a->count/a->wall) : 0;
}

static void record(Sample *a, const e3d_stats *st, int present, int64_t wall, size_t dma)
{
    if (!a->count || dma < a->min_dma) a->min_dma=dma;
    a->geo+=st->t_geom_us;
    a->raster+=st->t_raster_us;
    a->cpu_tri+=st->t_tris_us;
    a->copy+=st->t_copy_us;
    a->time[a->count++]=st->t_geom_us+st->t_raster_us;
    a->present+=present;
    a->wall+=wall;
}

static int compare_time(const void *p, const void *q)
{
    int a=*(const int *)p,b=*(const int *)q;
    return (a>b)-(a<b);
}

static void results(Bench *b)
{
    for (int k=0; k<2; k++) {
        Sample *a=&b->sample[k];
        int n=a->count;
        qsort(a->time,n,sizeof(int),compare_time);
        papp_log("SW %c n=%d fps=%d.%d geom=%d raster=%d render_p95=%d present=%d "
                 "cpu_tris=%d cpu_copy=%d us min_dma=%u B\n",'A'+k,n,fps10(a)/10,fps10(a)%10,
                 a->geo/n,a->raster/n,a->time[n*95/100-1],a->present/n,a->cpu_tri/n,
                 a->copy/n,(unsigned)a->min_dma);
    }
    papp_log("SW sampled frame hash mismatches=%u/9\n",b->mismatches);
}

static unsigned image_hash(Canvas c)
{
    unsigned h=2166136261u;
    for (int y=0; y<H; y++)
        for (int x=0; x<W; x++) h=(h^c.px[y*c.pitch+x])*16777619u;
    return h;
}

static void report(Canvas c, const Bench *b, const e3d_stats *st, int rev)
{
    char line[80];
    box(c,52,37,536,242,INK);
    label(c,-1,53,"SOLAR WAKE / 640X360",WHITE,3);
    snprintf(line,sizeof line,"P4 REV %d   %s   %dT   TILE EXT %d",rev,st->kernel,st->threads,st->tile_bufs_psram);
    label(c,-1,88,line,ICE,2);
    label(c,74,121,"   FPS   GEO   RASTER   P95   SHOW   DMA",WHITE,2);
    for (int k=0; k<2; k++) {
        const Sample *a=&b->sample[k];
        int n=a->count;
        snprintf(line,sizeof line,"%c %3d.%d %5d %7d %6d %6d %4uK",'A'+k,fps10(a)/10,
            fps10(a)%10,a->geo/n,a->raster/n,a->time[95*n/100-1],a->present/n,(unsigned)(a->min_dma/1024));
        label(c,74,149+27*k,line,k ? ICE : GOLD,2);
    }
    label(c,-1,209,"TIMES IN US / 360 FRAMES PER MODE",WHITE,2);
    snprintf(line,sizeof line,"IMAGE CHECK   %u/9 MATCH",9-b->mismatches);
    label(c,-1,246,line,b->mismatches ? PINK : ICE,2);
    controls(c,"A  PLAY","X  RETEST");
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
    int state=TITLE, rc=1;
    bool once=false;
    for (int i=1;i<argc;i++) {
        if (!strcmp(argv[i],"bench")) { state=BENCH; once=true; }
        if (!strcmp(argv[i],"single")) workers=1;
    }
    e3d_t *e=e3d_create(W,H,workers);
    Scene scene={0};
    if (!e || !scene_init(&scene,e)) { papp_log("SW scene allocation failed\n"); goto done; }
    papp_log("SW %s rev=%d display=%ux%u %uHz\n",papp_board_id(),rev,
             (unsigned)di.width,(unsigned)di.height,(unsigned)di.refresh_hz);
    static Bench b;
    b=(Bench){0};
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
            if ((hit&PAPP_BTN_X) || (tap && t.y>=295 && t.x>=W/2)) {
                state=BENCH;
                memset(&b,0,sizeof b);
                e3d_set_render_scale(e,100);
            } else if ((hit&(PAPP_BTN_A|PAPP_BTN_START)) || (tap && t.y>=295)) {
                state=PLAY;
                run=(Run){.lives=3};
                profile=e3d2_init(di.refresh_hz);
                e3d_set_render_scale(e,100);
                epoch=start;
                frames=sum=fps=0;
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
        bool boost=!bench || b.block==1 || b.block==2;
        int idx=b.frame-WARM;
        Run pose=run;
        if (bench) pose=replay(idx<0 ? b.frame%3*60+17 : idx);
        if (state==TITLE || state==REPORT) pose=replay(0);
        Canvas c={0};
        c.px=papp_disp_lock(surf,&c.pitch);
        if (!c.px || c.pitch<W) { papp_log("SW lock failed\n"); rc=2; break; }
        e3d_begin(e,c.px,c.pitch);
        scene_draw(&scene,e,&pose,boost);
        e3d_end(e);
        const e3d_stats *st=e3d_get_stats(e);
        if (tick++==0)
            papp_log("SW kernel=%s workers=%d tile_ext=%d\n",st->kernel,st->threads,st->tile_bufs_psram);
        char line[80];
        if (bench) {
            if (b.frame<3) {
                unsigned h=image_hash(c);
                if (!b.block) b.hashes[b.frame]=h;
                else if (b.hashes[b.frame]!=h) b.mismatches++;
            }
            box(c,0,0,W,34,INK);
            snprintf(line,sizeof line,"TEST %d/4   %c   640X360   %03d/180",b.block+1,boost?'B':'A',idx<0?0:idx+1);
            label(c,-1,9,line,WHITE,2);
            box(c,0,32,W*(b.frame+1)/(N+WARM),2,boost?ICE:GOLD);
        } else if (state==REPORT) {
            report(c,&b,st,rev);
        } else if (state==TITLE || state==END) {
            if (state==TITLE) {
                label(c,-1,27,"SOLAR WAKE",WHITE,6);
                label(c,-1,81,"FLY THROUGH GOLD / DODGE RED",GOLD,2);
            } else {
                label(c,-1,32,run.lives?"FINISH":"OUT OF POWER",WHITE,5);
                snprintf(line,sizeof line,"SCORE %06d   GATES %02d/24",run.score,run.passed);
                label(c,-1,84,line,GOLD,2);
            }
            controls(c,"A  PLAY","X  A/B TEST");
        } else {
            play_hud(c,&run);
            if (hud) {
                box(c,0,323,W,37,INK);
                snprintf(line,sizeof line,"%d FPS  %d%%  %s  %dT  DMA %uK",fps,profile.scale,st->kernel,st->threads,
                         (unsigned)(papp_mem_free_size(caps)/1024));
                label(c,-1,326,line,ICE,2);
                snprintf(line,sizeof line,"GEOM %d  RASTER %d  SHOW %d US  SRAM %uK",st->t_geom_us,
                         st->t_raster_us,show,(unsigned)(papp_mem_free_size(PAPP_MEM_FAST)/1024));
                label(c,-1,344,line,WHITE,2);
            }
        }
        label(c,W-39,10,state==TITLE?"EXIT":"BACK",WHITE,1);
        int64_t before=papp_time_us();
        if (papp_disp_present(surf)!=0) { papp_log("SW present failed\n"); rc=3; break; }
        int64_t end=papp_time_us();
        show=(int)(end-before);
        if (bench) {
            if (idx>=0) record(&b.sample[boost],st,show,end-start,papp_mem_free_size(caps));
            if (++b.frame==N+WARM) {
                b.frame=0;
                if (++b.block==4) {
                    results(&b);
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
    papp_disp_surface_destroy(surf);
    return rc;
}
