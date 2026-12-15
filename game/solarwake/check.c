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
static bool alive, test, failed;
static int presented, caption, hash_reports;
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
    memset(surface,0xa5,sizeof surface);
    memset(other,0xa5,sizeof other);
    int samples=0;
    for (int scale=100; scale>=70; scale-=15) {
        e3d_set_render_scale(e,scale);
        for (int i=0;i<N;i++) {
            Run r=replay(i);
            e3d_begin(e,surface+1,STRIDE);
            scene_draw(&s,e,&r,false);
            e3d_end(e);
            e3d_begin(e,other+1,STRIDE);
            scene_draw(&s,e,&r,true);
            e3d_end(e);
            assert(!memcmp(surface,other,sizeof surface));
            assert(surface[0]==0xa5a5 && surface[STRIDE*H+1]==0xa5a5);
            for (int y=0;y<H;y++)
                for(int x=W;x<STRIDE;x++) assert(surface[1+y*STRIDE+x]==0xa5a5);
            assert(e3d_get_stats(e)->tris_drawn>100);
            if (scale==100 && i==108) save_image("build/course.ppm",surface+1);
            samples++;
        }
    }
    printf("%d matching RGB565 frame pairs, including padding checks\n",samples);
    e3d_destroy(e);
    scene_free(&s);
}

void papp_log(const char *format,...)
{
    va_list ap;
    va_start(ap,format);
    if (strstr(format,"mismatches")) {
        assert(va_arg(ap,unsigned)==0);
        hash_reports++;
    } else if (strstr(format,"fps=")) {
        assert(va_arg(ap,int)=='A'+caption++);
        assert(va_arg(ap,int)==2*N);
    } else vprintf(format,ap);
    va_end(ap);
}
int papp_chip_rev(void) { return -1; }
const char *papp_board_id(void) { return "host"; }
bool papp_disp_info(papp_disp_info_t *di) { di->refresh_hz=48; return true; }
size_t papp_mem_free_size(uint32_t caps) { (void)caps; return 58000; }
int64_t papp_time_us(void) { return (int64_t)presented*30000+clock()*1000000LL/CLOCKS_PER_SEC; }
void papp_delay_ms(uint32_t ms) { (void)ms; }
bool papp_exit_requested(void) { return presented>(test?810:100); }
papp_surface_t *papp_disp_surface_create(const papp_surface_cfg_t *c)
{
    assert(!alive && c->width==W && c->height==H && c->buffers==2);
    alive=true;
    return &display;
}
void papp_disp_surface_destroy(papp_surface_t *p) { assert(p==&display && alive); alive=false; }
void *papp_disp_lock(papp_surface_t *p,int *stride)
{
    assert(p==&display && alive);
    *stride=STRIDE;
    return surface+1;
}
int papp_disp_present(papp_surface_t *p)
{
    assert(p==&display && alive);
    if (!test && !failed) {
        if (presented==0) save_image("build/title.ppm",surface+1);
        if (presented==39) save_image("build/play.ppm",surface+1);
    }
    if (test && presented==4*(N+WARM)+1) save_image("build/report.ppm",surface+1);
    presented++;
    return failed ? -1 : 0;
}
int papp_disp_touch(papp_surface_t *p,papp_touch_point_t *t,int n)
{
    assert(p==&display && n==1);
    *t=(papp_touch_point_t){.x=test?480:170,.y=320};
    return presented==1;
}
bool papp_input_gamepad(int player,papp_gamepad_t *pad)
{
    assert(player==0);
    if (presented==60 && !test) pad->buttons=PAPP_BTN_RIGHT;
    int end=test ? 4*(N+WARM)+2 : 80;
    if (presented==end || presented==end+2) pad->buttons=PAPP_BTN_B;
    return true;
}

int main(void)
{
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
    assert(solar_main(0,NULL)==0 && !alive && presented==82);
    presented=0;
    test=true;
    assert(solar_main(0,NULL)==0 && !alive && caption==2 && hash_reports==1);
    assert(presented==4*(N+WARM)+4);
    presented=0;
    failed=true;
    assert(solar_main(0,NULL)==3 && !alive && presented==1);
    puts("Solar Wake checks OK");
}
