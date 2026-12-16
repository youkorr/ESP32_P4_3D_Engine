/* Solar Wake. X forward, Y up, Z right. All distances in metres. */
#include "scene.h"
#include "e3d_port.h"
#include <math.h>
#include <stdlib.h>

#define SPACING 34.f
#define PILOT_X 11.f
#define LANE 3.4f
#define FOCAL 380.f
#define TAU 6.2831853f

int gate_lane(int gate)
{
    static const signed char lanes[GATES] = {
        0,-1,0,1,1,0,-1,-1, 0,1,0,-1,0,0,1,0, -1,0,1,1,0,-1,0,1
    };
    return lanes[gate % GATES];
}

static int blocked_lane(int gate)
{
    int goal = gate_lane(gate);
    return goal ? 0 : (gate % 2 ? 1 : -1);
}

void advance(Run *r, float target, float seconds)
{
    if (!r->lives || r->passed >= GATES) return;
    float step = fminf(1.f, seconds * 8.f);
    r->bank += (fminf(1.f, fmaxf(-1.f, target - r->lane)) - r->bank) * step;
    r->lane += (target - r->lane) * step;
    r->flash = fmaxf(0, r->flash - seconds);
    r->distance += seconds * (18 + r->passed * .85f);
    if (r->distance >= (r->passed + 1) * SPACING) {
        int gate = r->passed++;
        if (fabsf(r->lane - gate_lane(gate)) < .47f) {
            r->score += 100 * ++r->chain;
            r->flash = .28f;
        } else {
            r->chain = 0;
            if (fabsf(r->lane - blocked_lane(gate)) < .6f) {
                r->lives--;
                r->flash = .45f;
            }
        }
    }
}

/* Fixed camera poses, independent of CPU speed. Three levels of scenery. */
Run replay(int frame)
{
    float d = (frame % 60) * SPACING / 60.f;
    int gate = 8 * (frame / 60 % 3);
    return (Run){ .distance = gate * SPACING + d, .passed = gate, .lives = 3,
                  .lane = .7f * sinf(frame * .08f), .bank = .55f * cosf(frame * .08f) };
}

static uint16_t rgb(int r, int g, int b)
{
    return (uint16_t)(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3));
}

/* Paint the horizon once in external memory. No trig in the row callback. */
static void sunset(uint16_t *sky)
{
    unsigned seed = 79833;
    for (int x = 0; x < W; x++) {
        int ridge = 118 + 10 * sinf(x * .042f) + 6 * cosf(x * .125f) + 2 * cosf(x * .25f);
        int shore = 137 + 5 * sinf(x * .062f) + 3 * cosf(x * .15f);
        int dx = x - 392;
        for (int y = 0; y < H; y++) {
            seed = seed * 1664525u + 1013904223u;
            int k = seed >> 29, dy = y - 100, d = dx * dx + dy * dy;
            int a = y + k / 2;
            uint16_t c;
            if (y >= 145) {
                int wave = (int)(9 * sinf(y * 2.7f + x * .02f)) + k;
                c = rgb(27 + wave, 40 + wave, 96 + 2 * wave);
                if (y < 204 && abs(dx + 2 * wave) < 46 - (y-145)/2 && wave > 3)
                    c = rgb(233, 86 + wave, 126);
            } else if (y >= shore) c = rgb(44, 25, 82);
            else if (y >= ridge && (x < 330 || x > 450)) c = rgb(113, 48, 113);
            else if (d < 49 * 49 && (dy < 0 || y % 8 > dy / 12))
                c = rgb(255, 242 - (dy + 49), 171 - (dy + 49));
            else if (a < 80) c = rgb(15 + a * 2, 12 + a / 2, 54 + a);
            else c = rgb(175 + (a - 80) * 6 / 5, 52 + a - 80, 134 - (a - 80) / 2);
            if (y < 65 && (seed >> 24) == 1 && d > 2500) c = 0xffde;
            sky[y*W+x] = c;
        }
    }
}

typedef struct { float x,y,z; } Point;
typedef struct { e3d_mesh *m; int n; } Builder;

static void quad(Builder *b, Point a, Point c, Point d, Point f, unsigned color)
{
    Point p[4] = {a,c,d,f};
    int j = b->n * 4;
    for (int i = 0; i < 4; i++) {
        float *v = b->m->pos[j+i];
        v[0] = p[i].x;
        v[1] = p[i].y;
        v[2] = p[i].z;
    }
    for (int i = 0; i < 2; i++)
        b->m->tris[2*b->n+i] = (e3d_tri){ .v = {j,j+1+i,j+2+i},
            .r = color >> 16, .g = color >> 8, .b = color };
    b->n++;
}

static e3d_mesh *finish(Builder *b)
{
    if (b->n*2 != b->m->ntris) {
        e3d_mesh_free(b->m);
        return NULL;
    }
    e3d_mesh_finish(b->m, 45);
    return b->m;
}

static void strip(Builder *b, float x, float end, float y, float l, float r, unsigned color)
{
    quad(b,(Point){x,y,l},(Point){end,y,l},(Point){end,y,r},(Point){x,y,r},color);
}

static e3d_mesh *road(void)
{
    Builder b = {e3d_mesh_create(4*13, 2*13), 0};
    if (!b.m) return NULL;
    strip(&b,0,12,0,-5.7f,5.7f,0x151639);
    strip(&b,0,.06f,.008f,-5.7f,5.7f,0x423970);
    strip(&b,0,12,.006f,-.09f,.09f,0x24224b);
    for (int s = -1; s <= 1; s += 2) {
        strip(&b,0,12,.01f,4.95f*s,5.7f*s,0x34386b);
        strip(&b,0,12,.02f,5.45f*s,5.7f*s,0x32e6fc);
        strip(&b,0,12,.02f,4.9f*s,5.0f*s,0x917bea);
        strip(&b,0,6,.02f,1.66f*s,1.74f*s,0x9887cc);
        strip(&b,1,4,.03f,5.06f*s,5.38f*s,0xf34c96);
    }
    return finish(&b);
}

static Point arc(int i, float radius)
{
    float angle = TAU * i / 40;
    return (Point){0,radius*sinf(angle),radius*cosf(angle)};
}

static e3d_mesh *ring(void)
{
    Builder b = {e3d_mesh_create(4*80,2*80),0};
    if (!b.m) return NULL;
    for (int i=0; i<40; i++) {
        quad(&b,arc(i,1.45f),arc(i,1.63f),arc(i+1,1.63f),arc(i+1,1.45f),
             i%10 == 0 ? 0xff8133 : 0xffcb38);
        quad(&b,arc(i,1.37f),arc(i,1.45f),arc(i+1,1.45f),arc(i+1,1.37f),0xfffac3);
    }
    return finish(&b);
}

/* Same 160 triangles, but only three radii per angle to project. Keep the
 * last angle separate: sinf(TAU) need not be bit-identical to sinf(0). */
static e3d_mesh *indexed_ring(const e3d_mesh *src)
{
    if (!src) return NULL;
    e3d_mesh *m=e3d_mesh_create(41*3,src->ntris);
    if (!m) return NULL;
    const int offset[8]={1,2,5,4,0,1,4,3};
    for (int i=0;i<src->ntris;i++) {
        e3d_tri *t=&m->tris[i];
        *t=src->tris[i];
        for (int j=0;j<3;j++) {
            int v=t->v[j], id=3*(v/8)+offset[v%8];
            for (int k=0;k<3;k++) m->pos[id][k]=src->pos[v][k];
            t->v[j]=id;
        }
    }
    e3d_mesh_finish(m,45);
    return m;
}

static e3d_mesh *pylon(bool wall)
{
    Builder b = {e3d_mesh_create(4*7,2*7),0};
    if (!b.m) return NULL;
    float h = wall ? 3.3f : 11.f;
    unsigned neon = wall ? 0xff345a : 0x65eaff;
    quad(&b,(Point){0,0,-1},(Point){0,h,-1},(Point){0,h,1},(Point){0,0,1},wall ? 0x870e46 : 0x231c52);
    for (int s=-1; s<=1; s+=2) {
        quad(&b,(Point){0,0,s},(Point){0,h,s},(Point){2,h,s},(Point){2,0,s},wall ? 0xe32761 : 0x49307b);
        quad(&b,(Point){-.02f,0,s},(Point){-.02f,h,s},(Point){-.02f,h,.86f*s},(Point){-.02f,0,.86f*s},neon);
        float lo=wall ? .93f : h-1.f, hi=wall ? 2.38f : h-.4f;
        quad(&b,(Point){-.04f,lo,-s*.75f},(Point){-.04f,lo+.35f,-s*.75f},
             (Point){-.04f,hi+.35f,s*.75f},(Point){-.04f,hi,s*.75f},wall ? 0xffded8 : 0xf973c9);
    }
    return finish(&b);
}

/* Swept wings with raised tips, a pair of cyan thrusters and a glass canopy. */
static e3d_mesh *wings(void)
{
    Builder b={e3d_mesh_create(4*10,2*10),0};
    if (!b.m) return NULL;
    for (int s=-1; s<=1; s+=2) {
        Point nose={2,.1f,0}, tip={-1,.02f,1.65f*s}, root={-.87f,.18f,.31f*s};
        quad(&b,nose,tip,root,(Point){-.7f,.28f,0},0xebeefa);
        quad(&b,tip,root,(Point){-1.06f,-.09f,.31f*s},(Point){-1.12f,-.08f,1.65f*s},0x42459d);
        quad(&b,tip,(Point){-.8f,.065f,1.53f*s},(Point){-.99f,.45f,1.56f*s},
             (Point){-1.31f,.45f,1.65f*s},0xff7048);
        quad(&b,(Point){-.9f,.11f,.86f*s},(Point){.61f,.13f,.64f*s},
             (Point){.38f,.135f,.56f*s},(Point){-.93f,.17f,.67f*s},0xff532c);
        quad(&b,(Point){-1.13f,-.04f,.47f*s},(Point){-1.13f,.07f,.47f*s},
             (Point){-1.13f,.07f,1.37f*s},(Point){-1.13f,-.04f,1.37f*s},0x68f9ff);
    }
    return finish(&b);
}

bool scene_init(Scene *s, e3d_t *e)
{
    *s = (Scene){ .track=road(), .hoop=ring(), .barrier=pylon(true), .tower=pylon(false),
        .hull=wings(), .glass=e3d_mesh_sphere(1,16,10,57,152,239),
        .jet=e3d_mesh_sphere(1,10,6,56,235,255), .sky=e3d_port_ext_alloc(W*H*sizeof(uint16_t)) };
    s->indexed=indexed_ring(s->hoop);
    if (!s->track || !s->hoop || !s->indexed || !s->barrier || !s->tower || !s->hull ||
        !s->glass || !s->glass->nnorm || !s->jet || !s->sky) return false;
    sunset(s->sky);
    e3d_set_background(e,s->sky);
    e3d_set_focal(e,FOCAL);
    e3d_cam(e)->pos[1]=5;
    e3d_cam(e)->pitch=-6;
    *e3d_light_get(e)=(e3d_light){.pos={6,11,-4},.r=245,.g=240,.b=255};
    e3d_params_get(e)->shadows=false;
    return true;
}

void scene_free(Scene *s)
{
    e3d_mesh_free(s->track);
    e3d_mesh_free(s->hoop);
    e3d_mesh_free(s->indexed);
    e3d_mesh_free(s->tower);
    e3d_mesh_free(s->barrier);
    e3d_mesh_free(s->hull);
    e3d_mesh_free(s->glass);
    e3d_mesh_free(s->jet);
    if (s->sky) e3d_port_ext_free(s->sky);
    *s=(Scene){0};
}

static void submit(e3d_t *e, const e3d_mesh *m, e3d_mat transform, bool boost, bool lit)
{
    e3d_object o;
    e3d_object_init(&o,m);
    o.m=transform;
    uint32_t flags=lit ? 0 : E3D_UNLIT | E3D_DOUBLE_SIDED;
    o.flags=e3d2_material(flags,boost,e3d_params_get(e)->dither);
    e3d_draw(e,&o);
}

void scene_draw(const Scene *s, e3d_t *e, const Run *r, bool boost)
{
    e3d_mat m,part;
    int level = r->passed / 8;
    for (int i=0; i<17; i++) {
        float x = 12*(i+1)-fmodf(r->distance,12.f);
        e3d_move(&m,x-12,0,0);
        submit(e,s->track,m,boost,false);
        if ((i + (int)(r->distance/12))%2 && level == 0) continue;
        for (int side=-1; side<=1; side+=2) {
            e3d_move(&m,x,-3,side*8.6f);
            submit(e,s->tower,m,boost,false);
            if (level >= 2) {
                e3d_move(&m,x+6,-1,side*15.f);
                submit(e,s->tower,m,boost,false);
            }
        }
    }
    for (int g=r->passed; g<GATES && g<r->passed+5; g++) {
        float x=PILOT_X+(g+1)*SPACING-r->distance;
        e3d_move(&m,x,1.68f,LANE*gate_lane(g));
        submit(e,e3d_params_get(e)->fast_unlit ? s->indexed : s->hoop,m,boost,false);
        e3d_move(&m,x,0,LANE*blocked_lane(g));
        submit(e,s->barrier,m,boost,false);
    }
    e3d_rotate(&m,-19*r->bank,0,0);
    m.m[0][3]=PILOT_X;
    m.m[1][3]=1.36f+.06f*sinf(.4f*r->distance);
    m.m[2][3]=r->lane*LANE;
    submit(e,s->hull,m,boost,false);
    e3d_scale(&part,1.16f,.34f,.39f);
    part.m[1][3]=.25f;
    part.m[0][3]=.23f;
    e3d_mat cockpit=m;
    e3d_mul(&cockpit,&part);
    submit(e,s->glass,cockpit,boost,true);
    for (int side=-1; side<=1; side+=2) {
        e3d_scale(&part,.62f+.1f*sinf(4*r->distance),.065f,.15f);
        part.m[0][3]=-1.42f;
        part.m[2][3]=side*.91f;
        e3d_mat jet=m;
        e3d_mul(&jet,&part);
        submit(e,s->jet,jet,boost,false);
    }
}
