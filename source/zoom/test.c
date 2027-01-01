#define _POSIX_C_SOURCE 200809L
#include "wheel.h"
#include "session.h"
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int allocations, fail, live, writes, expected;
static char dictionaries[2];
static cp_ref alloc_ref(cp_ref p)
{
    if (++allocations == fail) return 0;
    ++live;
    return p;
}
static cp_ref dictionary(cp_ref a, long n, const void *k, const void *v)
{
    assert(!a && !n && !k && !v && allocations < 2);
    return alloc_ref(&dictionaries[allocations]);
}
static cp_ref string(cp_ref a, const char *str, uint32_t encoding)
{
    assert(!a && encoding == 0x08000100u);
    return alloc_ref((void *)str);
}
static void release(cp_ref obj) { assert(obj && live > 0); --live; }
static int number(cp_ref obj, cp_ref key, int64_t value)
{
    assert(obj == dictionaries+1 && !strcmp(key,"zoomDirection") && value == expected);
    return fail == 9;
}
static void set(cp_ref obj, cp_ref key, cp_ref value)
{
    if (!strcmp(key,"uuid")) assert(obj == dictionaries+1 && !strcmp(value,"cluster"));
    else if (!strcmp(key,"type")) assert(obj == dictionaries && !strcmp(value,"changeMapZoomLevel"));
    else assert(obj == dictionaries && !strcmp(key,"params") && value == dictionaries+1);
    ++writes;
}
static int submits;
static int submit(void *session, cp_ref cmd)
{
    assert(session == &submits && cmd == dictionaries);
    return ++submits == 2;
}
int main(void)
{
    struct zoom_state s = {0};
#define input(t,x) zoom_next(&s,t,1,1,x)
#define tick(t) zoom_next(&s,t,1,0,0)
    assert(input(0,1)==0 && tick(180)==-1 && input(181,-1)==1);
    assert(input(182,1)==-1 && input(183,-1)==-1 && tick(361)==1);
    assert(tick(550)==-1 && input(560,127)==0 && tick(561)==-1);
    assert(tick(740)==0 && input(741,-128)==-1 && tick(920)==1);
    assert(input(921,0)==-1 && tick(1120)==-1);
    assert(input(1200,-128)==1 && tick(3200)==-1);
    assert(input(3300,127)==0 && zoom_next(&s,3400,0,0,0)==-1 && tick(3600)==-1);
    assert(input(3700,99)==-1 && zoom_next(&s,3800,0,1,1)==-1);
    assert(input(UINT32_MAX-100,127)==0 && tick(78)==-1 && tick(79)==0);
    assert(input(80,0)==-1 && input(81,1)==0);
    for (int i=0;i<20;i++) assert(input(82+i,1)==-1);
    for (int i=1;i<=4;i++) assert(tick(81+i*180)==0);
    assert(tick(1000)==-1);
    struct cp_cf cf = {.dictionary=dictionary,.string=string,.set=set,
                       .set_i64=number,.release=release};
    assert(!zoom_command(&cf,"",0) && !zoom_command(&cf,"cluster",-1));
    for (expected=0;expected<=1;expected++) for (fail=0;fail<=9;fail++) {
        allocations = writes = 0;
        cp_ref cmd = zoom_command(&cf,"cluster",expected);
        if (fail) assert(!cmd && !writes);
        else { assert(cmd && writes==3); release(cmd); }
        assert(!live);
    }
    s = (struct zoom_state){0};
    expected = allocations = fail = 0;
    assert(zoom_dispatch(&s,0,1,1,127,&cf,"cluster",&submits,submit)==1);
    allocations = 0;
    assert(zoom_dispatch(&s,180,1,0,0,&cf,"cluster",&submits,submit)==-1);
    assert(zoom_dispatch(&s,360,1,0,0,&cf,"cluster",&submits,submit)==0);
    assert(zoom_dispatch(&s,500,1,1,1,&cf,"cluster",0,submit)==0);
    assert(submits==2 && !live);
    /* Decoded NavSD events through the same mock session. */
    struct navsd_zoom z = {.cf=&cf, .cluster_uuid="cluster",
                           .session=&submits, .submit=submit};
    submits = 2; /* The mock rejects its second call above. */
    allocations = 0;
    expected = ZOOM_OUT;
    assert(navsd_zoom_event(&z,0,1,44,1,1)==0);
    assert(navsd_zoom_event(&z,1,1,45,1,255)==1);
    allocations = 0;
    assert(navsd_zoom_event(&z,200,1,45,2,128)==1);
    allocations = 0;
    assert(navsd_zoom_tick(&z,380,1)==1);
    assert(navsd_zoom_event(&z,381,1,45,5,128)==0);
    assert(navsd_zoom_tick(&z,600,1)==0);
    expected = ZOOM_IN;
    allocations = 0;
    assert(navsd_zoom_event(&z,610,1,45,2,127)==1);
    assert(navsd_zoom_event(&z,620,1,45,1,127)==0);
    assert(navsd_zoom_tick(&z,900,1)==0);
    allocations = 0;
    expected = ZOOM_OUT;
    assert(navsd_zoom_event(&z,910,1,45,2,-128)==1);
    assert(navsd_zoom_tick(&z,920,0)==0);
    assert(navsd_zoom_tick(&z,1200,1)==0);
    assert(navsd_zoom_event(&z,1300,1,45,1,257)==0);
    assert(submits==7 && !live);
    /* Exercise the read-only WheelZoom file adapter with a real temp file. */
    struct wheel_reader reader = {0};
    char path[] = "/tmp/aanav-wheel-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
#define SAMPLE(t,active,data,want) do { \
    FILE *f = fopen(path,"wb"); assert(f); \
    assert(fputs(data,f) >= 0 && fclose(f)==0); \
    allocations = 0; \
    assert(wheel_poll_path(&reader,&z,t,active,path)==want && !live); \
} while (0)
    expected = ZOOM_IN;
    SAMPLE(0,1,"00000012 00000005\n",0);
    SAMPLE(10,1,"00000014 00000005\n",1);
    SAMPLE(50,1,"00000014 00000005\n",0);
    SAMPLE(190,1,"00000014 00000005\n",1);
    expected = ZOOM_OUT;
    SAMPLE(400,1,"00000014 00000006\n",1);
    SAMPLE(500,1,"00000014 ",0);
    SAMPLE(700,1,"00000015 00000006\n",0);
    SAMPLE(900,1,"00000001 00000000\n",0);
    SAMPLE(950,1,"00000002 00000001\n",0);
    SAMPLE(980,0,"00000003 00000001\n",0);
    SAMPLE(990,1,"00000004 00000001\n",0);
    SAMPLE(3100,1,"00000005 00000001\n",0);
    SAMPLE(3200,1,"0000000x 00000001\n",0);
    SAMPLE(3300,1,"00000006 00000001\nX",0);
    assert(unlink(path)==0);
    assert(wheel_poll_path(&reader,&z,3400,1,path)==0 && submits==10);
    /* Worker observes the actual encoder, not just a negotiated stream. */
    struct zoom_worker w = {0};
#define POLL(t,g,p,r,counts) zoom_sample(&w,t,&submits,g,p,r,counts,sizeof(counts)-1)
    assert(POLL(0,1,7,1,"00000000 00000000\n")==ZOOM_IDLE);
    assert(POLL(50,1,7,1,"00000001 00000000\n")==ZOOM_IDLE);
    assert(POLL(100,1,8,1,"00000001 00000000\n")==ZOOM_IDLE);
    assert(POLL(150,1,9,1,"00000003 00000000\n")==ZOOM_IN);
    assert(POLL(200,1,9,1,"00000003 00000000\n")==ZOOM_IDLE);
    assert(POLL(330,1,9,1,"00000003 00000000\n")==ZOOM_IN);
    assert(POLL(520,1,10,1,"00000003 00000001\n")==ZOOM_OUT);
    assert(POLL(570,1,11,1,"00000003 00000002\n")==ZOOM_IDLE);
    assert(POLL(620,2,12,1,"00000003 00000002\n")==ZOOM_IDLE);
    assert(POLL(720,2,13,1,"00000003 00000003\n")==ZOOM_IDLE);
    assert(POLL(920,2,13,1,"00000004 00000003\n")==ZOOM_IN);
    assert(POLL(1230,2,13,1,"00000005 00000003\n")==ZOOM_IDLE);
    assert(POLL(1280,2,14,1,"00000006 00000003\n")==ZOOM_IDLE);
    assert(POLL(1330,2,15,0,"00000007 00000003\n")==ZOOM_IDLE);
    assert(POLL(1380,0,16,1,"00000008 00000003\n")==ZOOM_IDLE);
    /* The encoder resumes after 500 ticks, before the next poll.
     * Neither a queued second step nor a new counter from the gap may leak. */
    w = (struct zoom_worker){0};
    assert(POLL(0,1,1,1,"00000000 00000000\n")==ZOOM_IDLE);
    assert(POLL(50,1,2,1,"00000000 00000000\n")==ZOOM_IDLE);
    assert(POLL(540,1,2,1,"00000002 00000000\n")==ZOOM_IN);
    assert(w.state.pending==1);
    assert(POLL(610,1,3,1,"00000003 00000000\n")==ZOOM_IDLE);
    assert(POLL(730,1,4,1,"00000003 00000000\n")==ZOOM_IDLE);
    assert(POLL(800,1,5,1,"00000004 00000000\n")==ZOOM_IN);

    /* A hold crossing a generation boundary stays inert until a fresh press. */
    assert(POLL(1100,1,6,1,"00000005+00000000\n")==ZOOM_IN);
    assert(POLL(1150,2,7,1,"00000005+00000000\n")==ZOOM_IDLE);
    assert(POLL(1200,2,8,1,"00000005+00000000\n")==ZOOM_IDLE);
    assert(POLL(1500,2,9,1,"00000005+00000000\n")==ZOOM_IDLE);
    assert(POLL(1600,2,10,1,"00000005-00000001\n")==ZOOM_OUT);
    for (unsigned i=1; i<=7; ++i)
        assert(POLL(1600+i*239,2,10+i,1,"00000005-00000001\n")==ZOOM_OUT);
    assert(POLL(3600,2,18,1,"00000005-00000001\n")==ZOOM_IDLE);
    assert(POLL(3900,2,19,1,"00000006+00000001\n")==ZOOM_IN);
    assert(POLL(4000,2,20,1,"00000006 00000001\n")==ZOOM_IDLE);
    assert(POLL(4200,2,21,1,"00000006 00000001\n")==ZOOM_IDLE);
    assert(POLL(4500,2,22,1,"00000007+00000001\n")==ZOOM_IN);
    assert(POLL(4700,2,23,1,"00000007-00000002\n")==ZOOM_OUT);
    assert(POLL(4900,2,24,1,"00000007-00000002\n")==ZOOM_IDLE);
    assert(POLL(5000,2,25,1,"00000007-00000002\n")==ZOOM_OUT);
    assert(POLL(5100,2,26,1,"00000007?00000002\n")==ZOOM_IDLE);
    assert(POLL(5400,2,27,1,"00000007-00000002\n")==ZOOM_IDLE);
    assert(POLL(5700,2,28,1,"00000007-00000002\n")==ZOOM_IDLE);
    puts("Cluster zoom state and command tests passed");
}
