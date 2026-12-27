#ifndef FROST_CRYPT_H
#define FROST_CRYPT_H
/* GLOBAL SETTINGS -> CRYPT: a small first person shooter with its own art and maps (crypt_art.h). Like snake.h it runs in
 * the controller's main loop only: nothing in the audio interrupt, nothing to the DSP, no flash writes.
 * PARA turns, a press shoots, the footswitch held down walks; PARA held for CRYPT_HOLD_MS leaves. Find the key, then
 * the gate. Positions are 1/256 of a map cell, angles 1024 to a turn (0 = right, 256 = down), distances of rays 1/4096. */
#include "crypt_art.h"
#define CRYPT_STEP_MS 50u
#define CRYPT_HOLD_MS 900u
#define CRYPT_VIEW 68                  /* rows of the 3D picture; the status line is below */
#define CRYPT_THINGS 20u
#define CRYPT_ORBS 4u
#define CRYPT_RADIUS 60
enum { CRYPT_TITLE, CRYPT_PLAY, CRYPT_NEXT, CRYPT_DEAD };
typedef struct { int16_t x,y;uint8_t kind,hp,awake,wait,hit,dying; } CryptThing;   /* hp 0 and not dying: gone */
static struct {
    CryptThing things[CRYPT_THINGS];
    struct { int16_t x,y,dx,dy;uint8_t left; } orbs[CRYPT_ORBS];
    uint16_t depth[160],shades[16][8];
    int x,y,angle,turn;                /* turn: still to be turned */
    unsigned state,level,health,ammo,key,score,best,count,cool,hurt,flash,message,refill,bob,left_total;
    unsigned held;uint32_t held_ms,next,entered;
} crypt;
static int crypt_sin(int a){a&=1023;return a<256?crypt_quarter[a]:a<512?crypt_quarter[512-a]:a<768?-crypt_quarter[a-512]:-crypt_quarter[1024-a];}
static int crypt_cos(int a){return crypt_sin(a+256);}
static int crypt_abs(int v){return v<0?-v:v;}
static unsigned crypt_map(void){return crypt.level%CRYPT_LEVELS;}
static unsigned crypt_wall(int cx,int cy)   /* 0 floor, 1 brick, 2 ice, 3 the gate */
{
    char c;if(cx<0 || cy<0 || cx>15 || cy>15)return 1;
    c=crypt_maps[crypt_map()][cy*16+cx];return c=='#'?1u:c=='%'?2u:c=='X'?3u:0u;
}
static unsigned crypt_blocked(int x,int y,int r)
{return crypt_wall((x-r)>>8,(y-r)>>8) || crypt_wall((x+r)>>8,(y-r)>>8) || crypt_wall((x-r)>>8,(y+r)>>8) || crypt_wall((x+r)>>8,(y+r)>>8);}
static int crypt_far(int dx,int dy){int a=crypt_abs(dx),b=crypt_abs(dy);return a>b?a+b*3/8:b+a*3/8;}   /* about the length */
static unsigned crypt_sees(int x,int y,int tx,int ty)
{
    int i,n=crypt_far(tx-x,ty-y)/48+1;
    for(i=1;i<n;++i)if(crypt_wall((x+(tx-x)*i/n)>>8,(y+(ty-y)*i/n)>>8))return 0;
    return 1;
}
static unsigned crypt_monster(const CryptThing *t){return t->kind<=CRYPT_CRAWLER;}
static void crypt_enter(uint32_t now)
{
    unsigned i;crypt.count=0;crypt.key=0;crypt.turn=0;crypt.angle=0;crypt.left_total=0;
    for(i=0;i<CRYPT_ORBS;++i)crypt.orbs[i].left=0;
    for(i=0;i<256u;++i){
        char c=crypt_maps[crypt_map()][i];int x=(int)(i%16u)*256+128,y=(int)(i/16u)*256+128;
        unsigned kind=c=='g'?CRYPT_GHOST:c=='c'?CRYPT_CRAWLER:c=='h'?CRYPT_HEART:c=='a'?CRYPT_AMMO:c=='k'?CRYPT_KEY:99u;
        if(c=='S'){crypt.x=x;crypt.y=y;}
        if(kind<=CRYPT_KEY && crypt.count<CRYPT_THINGS){
            CryptThing *t=&crypt.things[crypt.count++];
            t->x=(int16_t)x;t->y=(int16_t)y;t->kind=(uint8_t)kind;t->awake=t->hit=t->dying=0;t->wait=20;
            t->hp=(uint8_t)(kind==CRYPT_GHOST?3u:kind==CRYPT_CRAWLER?2u:1u);
            if(kind<=CRYPT_CRAWLER)++crypt.left_total;
        }
    }
    crypt.cool=crypt.hurt=crypt.flash=crypt.message=crypt.refill=0;crypt.state=CRYPT_PLAY;crypt.next=now+CRYPT_STEP_MS;crypt.entered=now;
}
static void crypt_start(uint32_t now){crypt.level=0;crypt.health=100;crypt.ammo=30;crypt.score=0;crypt_enter(now);}
static void crypt_open(void)
{
    static const uint8_t rgb[16][3]={{0,0,0},{34,38,52},{92,98,118},{132,140,160},{18,62,104},{52,128,178},{150,220,244},{250,196,70},
        {96,120,170},{196,214,240},{60,24,60},{70,190,255},{255,255,255},{134,44,30},{226,92,48},{255,210,84}};
    unsigned i,k;
    for(i=0;i<16u;++i)for(k=0;k<8u;++k){unsigned f=16u-k*2u+(k==7u);
        unsigned r=rgb[i][0]*f/16u,g=rgb[i][1]*f/16u,b=rgb[i][2]*f/16u;crypt.shades[i][k]=COLOR(r,g,b);}
    crypt.state=CRYPT_TITLE;crypt.held=0;crypt.level=0;
}
static void crypt_keep(void){if(crypt.score>crypt.best)crypt.best=crypt.score;}   /* the best until power off */
static void crypt_harm(unsigned n)
{
    crypt.hurt=4;
    if(n<crypt.health){crypt.health-=n;return;}
    crypt.health=0;crypt.state=CRYPT_DEAD;crypt.entered=gp5_ms();crypt_keep();
}
/* Where a point is on the screen: its depth ahead (1/256 cell), 0 when behind; *column its middle, *size a cell's height. */
static int crypt_project(int x,int y,int *column,int *size)
{
    int s=crypt_sin(crypt.angle),c=crypt_cos(crypt.angle),dx=x-crypt.x,dy=y-crypt.y;
    int ahead=(dx*c+dy*s)>>14,side=(dy*c-dx*s)>>14;
    if(ahead<40)return 0;
    *column=80+side*121/ahead;*size=80*256/ahead;return ahead;
}
static void crypt_shoot(void)
{
    unsigned i,best=CRYPT_THINGS;int near=99999,col,size,d;
    if(crypt.cool || !crypt.ammo)return;
    --crypt.ammo;crypt.cool=6;crypt.flash=3;
    for(i=0;i<crypt.count;++i){CryptThing *t=&crypt.things[i];
        if(!crypt_monster(t) || !t->hp)continue;
        t->awake|=(uint8_t)(crypt_far(t->x-crypt.x,t->y-crypt.y)<4*256);          /* the noise */
        d=crypt_project(t->x,t->y,&col,&size);
        if(d && d<near && crypt_abs(col-80)<size/3+7 && crypt_sees(crypt.x,crypt.y,t->x,t->y)){near=d;best=i;}}
    if(best<CRYPT_THINGS){CryptThing *t=&crypt.things[best];t->hit=3;t->awake=1;
        if(!--t->hp){t->dying=8;crypt.score+=t->kind==CRYPT_GHOST?100u:50u;--crypt.left_total;}}
}
static void crypt_orb(const CryptThing *t)
{
    unsigned i;int dx=crypt.x-t->x,dy=crypt.y-t->y,n=crypt_far(dx,dy)+1;
    for(i=0;i<CRYPT_ORBS;++i)if(!crypt.orbs[i].left){
        crypt.orbs[i].x=t->x;crypt.orbs[i].y=t->y;crypt.orbs[i].dx=(int16_t)(dx*30/n);crypt.orbs[i].dy=(int16_t)(dy*30/n);crypt.orbs[i].left=90;return;}
}
static void crypt_step(uint32_t now)      /* one step of CRYPT_STEP_MS */
{
    unsigned i;int k,nx,ny,far;
    if(crypt.cool)--crypt.cool;
    if(crypt.hurt)--crypt.hurt;
    if(crypt.flash)--crypt.flash;
    if(crypt.message)--crypt.message;
    if(crypt.ammo<5u && ++crypt.refill>=30u){crypt.refill=0;++crypt.ammo;}         /* never stuck without a shot */
    k=crypt.turn/2;if(!k)k=crypt.turn;
    crypt.angle=(crypt.angle+k)&1023;crypt.turn-=k;
    if(foot_state){
        nx=crypt.x+((crypt_cos(crypt.angle)*36)>>14);ny=crypt.y+((crypt_sin(crypt.angle)*36)>>14);++crypt.bob;
        if(!crypt_blocked(nx,crypt.y,CRYPT_RADIUS))crypt.x=nx;                     /* each way by itself: slides along walls */
        if(!crypt_blocked(crypt.x,ny,CRYPT_RADIUS))crypt.y=ny;
    }
    if(crypt_wall((crypt.x+100)>>8,crypt.y>>8)==3u){
        if(crypt.key){crypt.score+=250u;crypt.state=CRYPT_NEXT;crypt.entered=now;return;}
        crypt.message=20;
    }
    for(i=0;i<crypt.count;++i){
        CryptThing *t=&crypt.things[i];int dx=crypt.x-t->x,dy=crypt.y-t->y;unsigned sees;
        if(t->hit)--t->hit;
        if(t->dying){--t->dying;continue;}
        if(!t->hp)continue;
        far=crypt_far(dx,dy);
        if(!crypt_monster(t)){
            if(far>130)continue;
            if(t->kind==CRYPT_HEART){if(crypt.health>=100u)continue;crypt.health=crypt.health>70u?100u:crypt.health+30u;}
            else if(t->kind==CRYPT_AMMO)crypt.ammo=crypt.ammo>84u?99u:crypt.ammo+15u;
            else {crypt.key=1;crypt.score+=50u;}
            t->hp=0;continue;
        }
        sees=far<9*256 && crypt_sees(t->x,t->y,crypt.x,crypt.y);
        if(sees)t->awake=1;
        if(!t->awake)continue;
        if(t->wait)--t->wait;
        if(far>170){
            int v=(t->kind==CRYPT_CRAWLER?15:9)+(int)(crypt.level/CRYPT_LEVELS)*3,n=far+1;
            nx=t->x+dx*v/n;ny=t->y+dy*v/n;
            if(!crypt_blocked(nx,t->y,70))t->x=(int16_t)nx;
            if(!crypt_blocked(t->x,ny,70))t->y=(int16_t)ny;
            if(t->kind==CRYPT_GHOST && sees && !t->wait){crypt_orb(t);t->wait=50;}
        }else if(!t->wait){t->wait=20;crypt_harm(t->kind==CRYPT_GHOST?12u:8u);if(crypt.state!=CRYPT_PLAY)return;}
    }
    for(i=0;i<CRYPT_ORBS;++i)if(crypt.orbs[i].left){
        --crypt.orbs[i].left;crypt.orbs[i].x=(int16_t)(crypt.orbs[i].x+crypt.orbs[i].dx);crypt.orbs[i].y=(int16_t)(crypt.orbs[i].y+crypt.orbs[i].dy);
        if(crypt_wall(crypt.orbs[i].x>>8,crypt.orbs[i].y>>8))crypt.orbs[i].left=0;
        else if(crypt_far(crypt.x-crypt.orbs[i].x,crypt.y-crypt.orbs[i].y)<80){crypt.orbs[i].left=0;crypt_harm(10);if(crypt.state!=CRYPT_PLAY)return;}
    }
}
static void crypt_press(uint32_t now)
{
    crypt.held=1;crypt.held_ms=now;
    if(crypt.state==CRYPT_TITLE)crypt_start(now);
    else if(crypt.state==CRYPT_PLAY)crypt_shoot();
    else if((uint32_t)(now-crypt.entered)<700u)return;                               /* a press meant for the fight */
    else if(crypt.state==CRYPT_NEXT){++crypt.level;crypt_enter(now);}
    else crypt.state=CRYPT_TITLE;
}
static void crypt_turn(int detents){if(crypt.state==CRYPT_PLAY){crypt.turn+=detents*36;if(crypt.turn>512)crypt.turn=512;if(crypt.turn<-512)crypt.turn=-512;}}
/* The footswitch pressed: walks while playing (foot_state, in crypt_step), leaves on the other screens. */
static unsigned crypt_foot_leaves(void){return crypt.state!=CRYPT_PLAY && (crypt.state==CRYPT_TITLE || (uint32_t)(gp5_ms()-crypt.entered)>=700u);}
/* 1 = draw, 2 = leave. */
static unsigned crypt_tick(uint32_t now)
{
    unsigned n=0;
    if(crypt.held && (uint32_t)(now-crypt.held_ms)>=CRYPT_HOLD_MS){crypt.held=0;crypt_keep();return 2;}
    while(crypt.state==CRYPT_PLAY && (int32_t)(now-crypt.next)>=0){
        if(++n>4u){crypt.next=now+CRYPT_STEP_MS;break;}                              /* too slow: the game slows down */
        crypt.next+=CRYPT_STEP_MS;crypt_step(now);
    }
    return n!=0;
}
static void crypt_walls(void)
{
    int c,y,s=crypt_sin(crypt.angle),k=crypt_cos(crypt.angle);
    for(y=0;y<CRYPT_VIEW;++y){int d=crypt_abs(y-CRYPT_VIEW/2);rect(0,y,160,1,y<CRYPT_VIEW/2?COLOR(4+d/3,8+d/3,18+d):COLOR(14+d,14+d,18+d));}
    for(c=0;c<160;++c){
        int cam=(2*c-159)*169,rx=k-((s>>7)*cam>>8)*128/160,ry=s+((k>>7)*cam>>8)*128/160;   /* 0.66 of a view to each side */
        int ax=crypt_abs(rx),ay=crypt_abs(ry),gx=ax<17?1<<22:(1<<26)/ax,gy=ay<17?1<<22:(1<<26)/ay;
        int mx=crypt.x>>8,my=crypt.y>>8,fx=crypt.x&255,fy=crypt.y&255,sx,sy,side=0,dist,h,top,end,u,level;unsigned wall=0,n;
        const char *art;const uint16_t (*shade)[8]=(const uint16_t (*)[8])crypt.shades;uint32_t v,dv;uint16_t *p;
        sx=((rx<0?fx:256-fx)*gx)>>8;sy=((ry<0?fy:256-fy)*gy)>>8;
        for(n=0;n<40u && !wall;++n){
            if(sx<sy){sx+=gx;mx+=rx<0?-1:1;side=0;}else {sy+=gy;my+=ry<0?-1:1;side=1;}
            wall=crypt_wall(mx,my);
        }
        dist=side?sy-gy:sx-gx;if(dist<256)dist=256;
        crypt.depth[c]=(uint16_t)(dist>>4);                                         /* 1/256 cell */
        u=(side?crypt.x+(((dist>>2)*(rx>>2))>>14):crypt.y+(((dist>>2)*(ry>>2))>>14))&255;
        h=(80<<12)/dist;top=(CRYPT_VIEW-h)/2;end=top+h;dv=(16u<<16)/(unsigned)h;v=0;
        if(top<0){v=(uint32_t)(-top)*dv;top=0;}
        if(end>CRYPT_VIEW)end=CRYPT_VIEW;
        level=(dist>>13)+side;if(level>7)level=7;
        if(wall==3u && crypt.key)level=0;                                           /* the open gate shines */
        art=crypt_wall_art[(wall?wall:1u)-1u]+(u>>4);
        for(p=framebuffer+top*160+c,y=top;y<end;++y,p+=160,v+=dv){
            unsigned t=(unsigned char)art[((v>>16)&15u)*16u];*p=shade[t<='9'?t-'0':t-'A'+10u][level];}
    }
}
static void crypt_sprite(unsigned kind,int x,int y,unsigned white,int sunk,unsigned flip)   /* sunk: 0..8 eighths into the floor */
{
    int col,size,d=crypt_project(x,y,&col,&size),left,i,j,top,level;
    if(!d || size<2)return;
    if(size>200)size=200;
    left=col-size/2;top=(CRYPT_VIEW-size)/2+size*sunk/8;level=d>>9;if(level>6)level=6;
    if(left>=160 || left+size<=0)return;
    for(i=left<0?-left:0;i<size && left+i<160;++i){
        const char *art=crypt_art[kind]+(flip?15-i*16/size:i*16/size);
        if(crypt.depth[left+i]<(unsigned)d)continue;
        for(j=top<0?-top:0;j<size && top+j<CRYPT_VIEW && (!sunk || top+j<(CRYPT_VIEW+size)/2);++j){
            unsigned t=(unsigned char)art[(j*16/size)*16];
            if(t!='.')framebuffer[(top+j)*160+left+i]=white?0xFFFFu:crypt.shades[t<='9'?t-'0':t-'A'+10u][level];}
    }
}
static void crypt_things(void)      /* the farthest first */
{
    uint32_t done=0;unsigned i,n;
    for(n=0;n<crypt.count+CRYPT_ORBS;++n){
        int far=-1;unsigned pick=0;
        for(i=0;i<crypt.count+CRYPT_ORBS;++i){int d;
            if(done&(1u<<i))continue;
            if(i<crypt.count){const CryptThing *t=&crypt.things[i];if(!t->hp && !t->dying){done|=1u<<i;continue;}d=crypt_far(t->x-crypt.x,t->y-crypt.y);}
            else {if(!crypt.orbs[i-crypt.count].left){done|=1u<<i;continue;}d=crypt_far(crypt.orbs[i-crypt.count].x-crypt.x,crypt.orbs[i-crypt.count].y-crypt.y);}
            if(d>far){far=d;pick=i;}}
        if(far<0)return;
        done|=1u<<pick;
        if(pick<crypt.count){const CryptThing *t=&crypt.things[pick];
            crypt_sprite(t->kind,t->x,t->y,t->hit>1u,t->dying?8-t->dying:0,crypt_monster(t) && t->awake && ((crypt.next/300u+pick)&1u));}
        else crypt_sprite(CRYPT_ORB,crypt.orbs[pick-crypt.count].x,crypt.orbs[pick-crypt.count].y,0,0,0);
    }
}
static void crypt_icon(int x,int y,unsigned kind)       /* half size, its lower part */
{int i,j;for(j=0;j<8;++j)for(i=0;i<8;++i){unsigned t=(unsigned char)crypt_art[kind][(j*5/4+6)*16+i*2];if(t!='.')pixel(x+i,y+j,crypt.shades[t<='9'?t-'0':t-'A'+10u][0]);}}
static void crypt_status(void)
{
    char s[12];int i;
    rect(0,CRYPT_VIEW,160,12,BG);rect(0,CRYPT_VIEW,160,1,WIRE);
    crypt_icon(2,71,CRYPT_HEART);*number(s,crypt.health)=0;text(12,71,s,crypt.health<30u?COLOR(255,84,84):INK);
    crypt_icon(36,71,CRYPT_AMMO);*number(s,crypt.ammo)=0;text(46,71,s,crypt.ammo?INK:COLOR(255,84,84));
    if(crypt.key){uint16_t k=COLOR(255,210,84);rect(64,72,5,5,k);rect(66,74,1,1,BG);rect(69,74,6,1,k);rect(72,75,1,2,k);rect(74,75,1,2,k);}
    s[0]='L';*number(s+1,crypt.level+1u)=0;text(82,71,s,MUTED);
    *number(s,crypt.score)=0;i=(int)length(s);text(158-6*i,71,s,INK);
}
static void crypt_wand(void)        /* the crystal wand; it kicks with a shot and sways with the steps */
{
    static const int8_t sway[8]={0,1,2,1,0,-1,-2,-1};
    int x=80+(foot_state?sway[crypt.bob&7u]:0),y=CRYPT_VIEW-22+(crypt.cool>3u?4:0),i;
    if(crypt.flash){for(i=0;i<8;++i)rect(x-i,y-8+i,2*i+1,1,COLOR(70,190,255));for(i=0;i<8;++i)rect(x-i,y+7-i,2*i+1,1,COLOR(150,220,244));line(x,y-6,80,CRYPT_VIEW/2,INK);}
    for(i=0;i<5;++i)rect(x-i,y+i,2*i+1,1,COLOR(150,220,244));
    for(i=0;i<5;++i)rect(x-4+i,y+5+i,9-2*i,1,COLOR(52,128,178));
    rect(x-1,y+2,1,5,INK);
    rect(x-6,y+8,3,5,COLOR(250,196,70));rect(x+4,y+8,3,5,COLOR(250,196,70));rect(x-6,y+12,13,2,COLOR(180,130,40));
    for(i=y+14;i<CRYPT_VIEW;++i){rect(x-3,i,7,1,COLOR(86,58,44));rect(x-2,i,2,1,COLOR(130,92,66));}
}
static void crypt_draw(void)
{
    char s[24],*q;int i;
    if(crypt.state==CRYPT_TITLE){
        rect(0,0,160,80,BG);
        text_big(8,5,"CRYPT",COLOR(150,220,244),3);
        for(i=0;i<256;++i){unsigned t=(unsigned char)crypt_art[CRYPT_GHOST][i];if(t!='.')rect(112+i%16*3,1+i/16*3,3,3,crypt.shades[t<='9'?t-'0':t-'A'+10u][0]);}
        text(8,32,"PARA:TURN+SHOOT",INK);text(8,42,"HOLD FOOT:WALK",INK);text(8,52,"HOLD PARA:EXIT",MUTED);
        text(8,70,"PRESS TO PLAY",COLOR(250,196,70));
        if(crypt.best){*number(s,crypt.best)=0;text(152-6*(int)length(s),70,s,MUTED);}
        return;
    }
    crypt_walls();crypt_things();crypt_wand();crypt_status();
    if(crypt.hurt){rect(0,0,160,3,COLOR(220,30,30));rect(0,CRYPT_VIEW-3,160,3,COLOR(220,30,30));rect(0,0,3,CRYPT_VIEW,COLOR(220,30,30));rect(157,0,3,CRYPT_VIEW,COLOR(220,30,30));}
    if(crypt.message)text_center(8,"FIND THE KEY",COLOR(250,196,70),1);
    if(crypt.state==CRYPT_PLAY)return;
    round_box(22,14,116,42,4,BG,crypt.state==CRYPT_DEAD?COLOR(255,84,84):COLOR(250,196,70));
    text_center(19,crypt.state==CRYPT_DEAD?"GAME OVER":"LEVEL DONE",crypt.state==CRYPT_DEAD?COLOR(255,84,84):COLOR(250,196,70),crypt.state==CRYPT_DEAD?2u:1u);
    q=s;{const char *t="SCORE ";while(*t)*q++=*t++;}*number(q,crypt.score)=0;
    text_center(36,s,INK,1);text_center(46,"PRESS PARA",MUTED,1);
}
#endif
