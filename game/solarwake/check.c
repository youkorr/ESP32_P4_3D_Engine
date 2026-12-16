/* Host tests. Execute the real app loop through a minimal mock of the public
 * PAPP interfaces. Deliberately use a padded, unaligned output surface. */
#define main solar_main
#include "main.c"
#undef main
#include <assert.h>
#include <stdarg.h>
#include <time.h>

enum { STRIDE=W+3 };
static uint16_t surface[STRIDE*H+2], other[STRIDE*H+2];
enum { START=SETTLE+BURST, RUN=BLOCKS*PASS, SHOWN=8*PASS+4*STAGES };
enum { GAME, TEST, CLI, ABORT_RAW, OOM, ERROR_SHOW };
static bool alive;
static int scenario, presented, caption, hash_reports, frame, buffers, cur, created;
static int64_t elapsed;
static uint16_t *const pages[]={surface+1,other+1};
static struct papp_surface { int dummy; } display;

static void save_image(const char *file, const uint16_t *src)
{
    FILE *f=fopen(file,"wb");
    assert(f);
    fprintf(f,"P6\n%d %d\n255\n",W,H);
    for (int y=0;y<H;y++)
        for (int x=0;x<W;x++) {
            unsigned c=src[STRIDE*y+x];
            fputc((c>>11)*255/31,f);
            fputc(((c>>5)&63)*255/63,f);
            fputc((c&31)*255/31,f);
        }
    assert(!fclose(f));
}

static void pair_test(void)
{
    e3d_t *e=e3d_create(W,H,2);
    Scene s={0};
    assert(e && scene_init(&s,e));
    assert(s.hoop->nverts==320 && s.indexed->nverts==123 && s.indexed->ntris==s.hoop->ntris);
    for (int t=0;t<s.hoop->ntris;t++)
        for (int k=0;k<3;k++)
            assert(!memcmp(s.hoop->pos[s.hoop->tris[t].v[k]],
                           s.indexed->pos[s.indexed->tris[t].v[k]],sizeof(*s.hoop->pos)));
    memset(surface,0xa5,sizeof surface);
    memset(other,0xa5,sizeof other);
    int samples=0;
    for (int scale=100; scale>=70; scale-=15) {
        e3d_set_render_scale(e,scale);
        for (int i=0;i<N;i++) {
            Run r=replay(i);
            e3d_params_get(e)->fast_unlit=false;
            e3d_params_get(e)->fast_bands=false;
            e3d_begin(e,surface+1,STRIDE);
            scene_draw(&s,e,&r,false);
            e3d_end(e);
            for (int path=0;path<3;path++) {
                e3d_params_get(e)->fast_unlit=path>=1;
                e3d_params_get(e)->fast_bands=path==2;
                e3d_begin(e,other+1,STRIDE);
                scene_draw(&s,e,&r,true);
                e3d_end(e);
                if (memcmp(surface,other,sizeof surface)) {
                    fprintf(stderr,"Mismatch at scale=%d pose=%d path=%d\n",scale,i,path);
                    abort();
                }
                samples++;
            }
            assert(surface[0]==0xa5a5 && surface[STRIDE*H+1]==0xa5a5);
            for (int y=0;y<H;y++)
                for(int x=W;x<STRIDE;x++) assert(surface[1+y*STRIDE+x]==0xa5a5);
            assert(e3d_get_stats(e)->tris_drawn>100);
            if (scale==100 && i==108) save_image("build/course.ppm",surface+1);
        }
    }
    printf("%d matching RGB565 frame pairs, including padding checks\n",samples);
    /* A real PAPP surface has a tight stride. Exercise the direct-copy
     * shortcut on a bare sky and on the complete three-stage replay. */
    e3d_set_render_scale(e,100);
    for (int i=-1;i<N;i++) {
        Run r=replay(i<0 ? 0 : i);
        for (int v=0;v<=1;v++) {
            e3d_params_get(e)->fast_unlit=v;
            e3d_params_get(e)->fast_bands=v;
            e3d_begin(e,v ? other : surface,W);
            if (i>=0) scene_draw(&s,e,&r,true);
            e3d_end(e);
        }
        assert(!memcmp(surface,other,W*H*sizeof(*surface)));
    }
    puts("181 tight-stride pairs matched");
    e3d_destroy(e);
    scene_free(&s);
}

void papp_log(const char *format,...)
{
    va_list ap;
    va_start(ap,format);
    if (strstr(format,"mismatches")) {
        assert(va_arg(ap,unsigned)==0);
        assert(va_arg(ap,int)==33);
        hash_reports++;
    } else if (strstr(format,"fps=")) {
        assert(va_arg(ap,int)=='A'+caption++);
        assert(va_arg(ap,int)==2*N);
        for (int i=0;i<6;i++) (void)va_arg(ap,int);
        int show=va_arg(ap,int);
        assert(offscreen(caption-1) ? show==0 : show>=10833);
    } else vprintf(format,ap);
    va_end(ap);
}
int papp_chip_rev(void) { return -1; }
const char *papp_board_id(void) { return "host"; }
bool papp_disp_info(papp_disp_info_t *di) { di->refresh_hz=60; return true; }
size_t papp_mem_free_size(uint32_t caps) { (void)caps; return 58000; }
int64_t papp_time_us(void) { return elapsed+clock()*1000000LL/CLOCKS_PER_SEC; }
void papp_delay_ms(uint32_t ms) { (void)ms; }
bool papp_exit_requested(void) { return frame>START+RUN+8; }
papp_surface_t *papp_disp_surface_create(const papp_surface_cfg_t *c)
{
    assert(!alive && c->width==W && c->height==H);
    assert(c->buffers==2 && !created);
    if (scenario==OOM) return NULL;
    created++;
    buffers=c->buffers;
    cur=0;
    alive=true;
    return &display;
}
void papp_disp_surface_destroy(papp_surface_t *p) { assert(p==&display && alive); alive=false; }
void *papp_disp_lock(papp_surface_t *p,int *stride)
{
    assert(p==&display && alive);
    *stride=STRIDE;
    return pages[cur];
}
int papp_disp_present(papp_surface_t *p)
{
    assert(p==&display && alive);
    if (scenario==GAME) {
        if (frame==0) save_image("build/title.ppm",pages[cur]);
        if (frame==START+39) save_image("build/play.ppm",pages[cur]);
    }
    int step=frame-START-(scenario!=CLI);
    if ((scenario==TEST || scenario==CLI) && step>=0 && step<RUN && offscreen(order[step/PASS])) {
        /* There must never be a presentation during C or F's timed frames. */
        assert(step%(STEP+PREP)==0);
        if (scenario==TEST && step==2*PASS) save_image("build/raw.ppm",pages[cur]);
    }
    if (scenario==TEST && step==RUN) save_image("build/report.ppm",pages[cur]);
    cur=(cur+1)%buffers;
    elapsed+=10833;
    presented++;
    return scenario==ERROR_SHOW ? -1 : 0;
}
int papp_disp_touch(papp_surface_t *p,papp_touch_point_t *t,int n)
{
    assert(p==&display && n==1);
    *t=(papp_touch_point_t){.x=scenario==GAME?170:480,.y=320};
    return scenario!=CLI && frame==1;
}
bool papp_input_gamepad(int player,papp_gamepad_t *pad)
{
    assert(player==0);
    frame++;
    elapsed+=10000;
    if (frame==START+60 && scenario==GAME) pad->buttons=PAPP_BTN_RIGHT;
    int end=scenario==GAME ? START+80 : START+RUN+2;
    if (scenario==ABORT_RAW) end=START+2*PASS+12;
    if (scenario!=CLI && (frame==end || frame==end+2)) pad->buttons=PAPP_BTN_B;
    return true;
}

static int app(int kind)
{
    assert(!alive);
    frame=-1;
    scenario=kind;
    caption=hash_reports=presented=created=0;
    char *args[]={"solarwake","bench"};
    int result=solar_main(kind==CLI ? 2 : 0,args);
    assert(!alive);
    return result;
}

int main(void)
{
    Bench selection={0};
    for (int i=0;i<MODES;i++) selection.sample[i].wall=10000;
    selection.sample[RAW3].wall=5000;
    assert(select_play(&selection)==FAST);
    selection.sample[GEO].wall=9700;
    assert(select_play(&selection)==GEO);
    selection.sample[FULL].wall=9200;
    assert(select_play(&selection)==FULL);
    selection.mismatches=1;
    assert(select_play(&selection)==BASE);
    assert(rate10(48,1000000)==480);
    assert(rate10(48,0)==0);
    assert(e3d2_calibrate(60,482).budget_us==18750);
    assert(e3d2_calibrate(60,0).budget_us==15000);
    assert(e3d2_calibrate(0,2000).budget_us==15000);
    e3d2_profile p=e3d2_init(48);
    assert(p.budget_us==18750);
    assert(e3d2_update(&p,20000)==100);
    assert(e3d2_update(&p,21000)==85);
    for (int i=0;i<4;i++) e3d2_update(&p,1000);
    assert(p.scale==100);
    assert(e3d2_material(E3D_UNLIT,true,false)==(E3D_UNLIT|E3D_FLAT));
    assert(e3d2_material(E3D_UNLIT,true,true)==E3D_UNLIT);
    assert(e3d2_material(E3D_UNLIT|E3D_FLOOR,true,false)==(E3D_UNLIT|E3D_FLOOR));
    assert(!e3d2_material(0,true,false));
    Run r={.lives=3};
    for (int i=0;i<4000 && r.passed<GATES;i++) advance(&r,gate_lane(r.passed),.016f);
    assert(r.passed==GATES && r.lives==3 && r.score==30000);
    r=(Run){.lives=3};
    for (int i=0;i<1000 && r.lives;i++) advance(&r,0,.016f);
    assert(!r.lives);
    pair_test();
    assert(app(GAME)==0 && presented==START+82);
    assert(app(TEST)==0 && caption==MODES && hash_reports==1);
    assert(presented==START+SHOWN+4 && created==1);
    assert(app(CLI)==0 && caption==MODES && hash_reports==1);
    assert(presented==START+SHOWN && created==1);
    assert(app(ABORT_RAW)==0 && created==1 && !caption);
    assert(app(OOM)==1 && created==0 && !caption);
    assert(app(ERROR_SHOW)==3 && presented==1);
    puts("A-F: 360 frames each, 33 hashes matched, no timed RAW presents");
    puts("Solar Wake checks OK");
}
