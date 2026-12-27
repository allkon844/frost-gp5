#ifndef FROST_SNAKE_H
#define FROST_SNAKE_H
/* GLOBAL SETTINGS -> SNAKE: a small game on the pedal's screen. The controller's main loop only: nothing here runs in
 * the audio interrupt, sends anything to the DSP or writes flash (the best scores go out with the settings, when their
 * menu closes). PARA turns the snake a quarter left or right a detent; a press starts and pauses; the footswitch leaves.
 * The field is 26 x 12 cells of 6 pixels under a score line; its edges wrap round where the maze has no wall. Each food
 * is 10 points, one segment and a little more speed; every fifth brings a bonus that is worth less the longer it waits. */
#define SNAKE_W 26
#define SNAKE_H 12
#define SNAKE_CELLS (SNAKE_W*SNAKE_H)
#define SNAKE_NONE 0xFFFFu
#define SNAKE_BONUS_STEPS 45u
#define SNAKE_TURNS 3u
enum { SNAKE_TITLE, SNAKE_PLAY, SNAKE_PAUSE, SNAKE_OVER };
static struct {
    uint16_t body[SNAKE_CELLS];        /* a ring of cells, y*W+x: `head` is the newest, `count` long */
    uint8_t solid[SNAKE_CELLS];        /* 0 free, 1 wall, 2 snake */
    unsigned head,count,grow,dir,state,maze,eaten,score,record,won;
    unsigned food,bonus,bonus_left;    /* cells (SNAKE_NONE: none) and the steps the bonus still waits */
    uint8_t turns[SNAKE_TURNS];unsigned queued;   /* directions still to take, one a step */
    uint32_t next,random;
} snake;
static const char *const snake_mazes[SNAKE_MAZES]={"OPEN","BOX","GATES","ROOMS"};
static unsigned snake_wall(unsigned maze,int x,int y)
{
    int edge=x==0 || y==0 || x==SNAKE_W-1 || y==SNAKE_H-1;
    if(maze==1u)return (unsigned)edge;
    if(maze==2u)return edge && (x<10 || x>15) && (y<4 || y>7);
    if(maze==3u)return (x==13 && (y<3 || y>8)) || (y==6 && (x<8 || x>18));
    return 0;
}
static unsigned snake_step_from(unsigned cell,unsigned dir)   /* 0 right, 1 down, 2 left, 3 up; over an edge to the other side */
{
    unsigned x=cell%SNAKE_W,y=cell/SNAKE_W;
    if(dir==0u)x=(x+1u)%SNAKE_W;else if(dir==1u)y=(y+1u)%SNAKE_H;
    else if(dir==2u)x=(x+SNAKE_W-1u)%SNAKE_W;else y=(y+SNAKE_H-1u)%SNAKE_H;
    return y*SNAKE_W+x;
}
static unsigned snake_cell(unsigned back){return snake.body[(snake.head+SNAKE_CELLS-back)%SNAKE_CELLS];}   /* 0 = the head */
static unsigned snake_place(void)      /* a free cell, each as likely as the next */
{
    unsigned i,n=0,k;
    for(i=0;i<SNAKE_CELLS;++i)n+=!snake.solid[i] && i!=snake.food && i!=snake.bonus;
    if(!n)return SNAKE_NONE;
    snake.random^=snake.random<<13;snake.random^=snake.random>>17;snake.random^=snake.random<<5;
    k=snake.random%n;
    for(i=0;i<SNAKE_CELLS;++i)if(!snake.solid[i] && i!=snake.food && i!=snake.bonus && !k--)return i;
    return SNAKE_NONE;
}
static unsigned snake_period(void){unsigned fast=snake.eaten*4u;return fast>=130u?100u:230u-fast;}   /* ms a step */
static void snake_open(void){snake.state=SNAKE_TITLE;snake.record=0;}
static void snake_start(uint32_t now)
{
    unsigned i;
    for(i=0;i<SNAKE_CELLS;++i)snake.solid[i]=(uint8_t)snake_wall(snake.maze,(int)(i%SNAKE_W),(int)(i/SNAKE_W));
    snake.count=4u;snake.head=3u;
    for(i=0;i<4u;++i){snake.body[i]=(uint16_t)(4u*SNAKE_W+3u+i);snake.solid[snake.body[i]]=2u;}
    snake.grow=snake.dir=snake.eaten=snake.score=snake.record=snake.won=snake.queued=snake.bonus_left=0;
    snake.random^=now*2654435761u;if(!snake.random)snake.random=1u;
    snake.food=snake.bonus=SNAKE_NONE;snake.food=snake_place();
    snake.state=SNAKE_PLAY;snake.next=now+600u;
}
static void snake_end(void)
{
    snake.state=SNAKE_OVER;
    if(snake.score>globals.snake_best[snake.maze]){globals.snake_best[snake.maze]=snake.score;settings_dirty=1;snake.record=1u;}
}
static void snake_press(uint32_t now)
{
    if(snake.state==SNAKE_PLAY)snake.state=SNAKE_PAUSE;
    else if(snake.state==SNAKE_PAUSE){snake.state=SNAKE_PLAY;snake.next=now+400u;}
    else if(snake.state==SNAKE_TITLE || (int32_t)(now-snake.next)>=0)snake_start(now);   /* not by a press meant for the lost game */
}
static void snake_turn(int detents,uint32_t now)
{
    int right=detents>0,k=right?detents:-detents;
    if(snake.state==SNAKE_TITLE){snake.maze=(unsigned)(((int)snake.maze+detents%(int)SNAKE_MAZES+(int)SNAKE_MAZES)%(int)SNAKE_MAZES);return;}
    if(snake.state==SNAKE_OVER){if((int32_t)(now-snake.next)>=0)snake.state=SNAKE_TITLE;return;}
    if(snake.state!=SNAKE_PLAY)return;
    while(k-- && snake.queued<SNAKE_TURNS){
        unsigned from=snake.queued?snake.turns[snake.queued-1u]:snake.dir;
        snake.turns[snake.queued++]=(uint8_t)((from+(right?1u:3u))&3u);
    }
}
/* One step when it is due; 1 = draw. */
static unsigned snake_tick(uint32_t now)
{
    unsigned to,i,tail,moved=0;
    if(snake.state!=SNAKE_PLAY || (int32_t)(now-snake.next)<0)return 0;
    snake.next=now+snake_period();
    if(snake.queued){snake.dir=snake.turns[0];for(i=1;i<snake.queued;++i)snake.turns[i-1u]=snake.turns[i];--snake.queued;}
    to=snake_step_from(snake_cell(0),snake.dir);
    if(snake.grow)--snake.grow;
    else {tail=snake_cell(snake.count-1u);snake.solid[tail]=0;--snake.count;moved=1u;}   /* first, so the head may follow the tail */
    if(snake.solid[to]){
        if(moved){++snake.count;snake.solid[snake_cell(snake.count-1u)]=2u;}   /* the picture of the crash: unmoved */
        snake_end();snake.next=now+700u;return 1;
    }
    snake.head=(snake.head+1u)%SNAKE_CELLS;snake.body[snake.head]=(uint16_t)to;snake.solid[to]=2u;++snake.count;
    if(snake.bonus!=SNAKE_NONE && !--snake.bonus_left)snake.bonus=SNAKE_NONE;
    if(to==snake.bonus){snake.score+=10u+snake.bonus_left;snake.bonus=SNAKE_NONE;}
    if(to==snake.food){
        ++snake.eaten;snake.score+=10u;++snake.grow;
        snake.food=SNAKE_NONE;snake.food=snake_place();
        if(snake.food==SNAKE_NONE){snake.won=1u;snake_end();snake.next=now+700u;return 1;}
        if(snake.eaten%5u==0u && snake.bonus==SNAKE_NONE && (snake.bonus=snake_place())!=SNAKE_NONE)snake.bonus_left=SNAKE_BONUS_STEPS;
    }
    return 1;
}
#define SNAKE_FIELD COLOR(10,20,38)
#define SNAKE_BODY COLOR(52,210,150)
#define SNAKE_HEAD COLOR(150,255,205)
#define SNAKE_CRASH COLOR(255,84,84)
#define SNAKE_FOOD COLOR(255,120,72)
#define SNAKE_BONUS COLOR(255,212,64)
static void snake_shape(unsigned cell,int inset,unsigned joined,uint16_t c)   /* joined: a bit for each direction with a neighbour */
{
    int x=2+(int)(cell%SNAKE_W)*6,y=8+(int)(cell/SNAKE_W)*6,s=6-2*inset;
    rect(x+inset,y+inset,s,s,c);
    if(joined&1u)rect(x+6-inset,y+inset,inset,s,c);
    if(joined&2u)rect(x+inset,y+6-inset,s,inset,c);
    if(joined&4u)rect(x,y+inset,inset,s,c);
    if(joined&8u)rect(x+inset,y,s,inset,c);
}
static unsigned snake_joint(unsigned a,unsigned b)
{unsigned d;for(d=0;d<4u;++d)if(snake_step_from(a,d)==b)return 1u<<d;return 0;}
static void snake_field(void)
{
    unsigned i;
    rect(0,8,160,72,WIRE);rect(2,8,156,72,SNAKE_FIELD);
    for(i=0;i<SNAKE_CELLS;++i)if(snake.solid[i]==1u){int x=2+(int)(i%SNAKE_W)*6,y=8+(int)(i/SNAKE_W)*6;rect(x,y,6,6,WIRE);rect(x+1,y+1,4,4,SELECTION);}
    if(snake.food!=SNAKE_NONE){int x=2+(int)(snake.food%SNAKE_W)*6,y=8+(int)(snake.food/SNAKE_W)*6;
        rect(x+1,y+2,4,3,SNAKE_FOOD);rect(x+2,y+1,2,5,SNAKE_FOOD);pixel(x+3,y,SNAKE_BODY);}
    if(snake.bonus!=SNAKE_NONE){int x=2+(int)(snake.bonus%SNAKE_W)*6,y=8+(int)(snake.bonus/SNAKE_W)*6;
        rect(x,y+2,6,2,SNAKE_BONUS);rect(x+2,y,2,6,SNAKE_BONUS);rect(x+1,y+1,4,4,SNAKE_BONUS);pixel(x+2,y+2,INK);}
    for(i=snake.count;i--;){
        unsigned at=snake_cell(i),joined=0;
        if(i)joined|=snake_joint(at,snake_cell(i-1u));
        if(i+1u<snake.count)joined|=snake_joint(at,snake_cell(i+1u));
        snake_shape(at,i && i+1u==snake.count?2:i?1:0,joined,i?SNAKE_BODY:snake.state==SNAKE_OVER && !snake.won?SNAKE_CRASH:SNAKE_HEAD);
    }
    {   /* two eyes, forward on the head */
        int x=2+(int)(snake_cell(0)%SNAKE_W)*6,y=8+(int)(snake_cell(0)/SNAKE_W)*6;unsigned d=snake.dir;
        if(d&1u){int e=y+(d==1u?3:1);rect(x+1,e,1,2,BG);rect(x+4,e,1,2,BG);}
        else {int e=x+(d==0u?3:1);rect(e,y+1,2,1,BG);rect(e,y+4,2,1,BG);}
    }
}
static void snake_number(int x,int y,unsigned n,uint16_t c,int from_right)
{char s[12];*number(s,n)=0;text(from_right?x-((int)length(s)*6-1):x,y,s,c);}
static void snake_panel(const char *title,uint16_t c)
{
    char s[24],*q=s;const char *t=snake.record?"NEW BEST ":"SCORE ";
    round_box(22,18,116,46,4,BG,c);
    text_center(24,title,c,2);
    while(*t)*q++=*t++;*number(q,snake.score)=0;
    text_center(43,s,snake.record?SNAKE_BONUS:INK,1);
    text_center(53,snake.state==SNAKE_PAUSE?"PRESS TO GO ON":"PRESS TO PLAY",MUTED,1);
}
static void snake_draw(void)
{
    int x,y;
    if(snake.state==SNAKE_TITLE){
        text_big(8,6,"SNAKE",SNAKE_BODY,3);
        round_box(100,3,54,28,2,SNAKE_FIELD,WIRE);   /* the maze, two pixels a cell */
        for(y=0;y<SNAKE_H;++y)for(x=0;x<SNAKE_W;++x)if(snake_wall(snake.maze,x,y))rect(101+2*x,5+2*y,2,2,INK);
        rect(3,36,154,20,SELECTION);
        for(y=0;y<7;++y){x=y<4?y:6-y;rect(14-2*x,39+2*y,2,2,FOCUS);rect(144+2*x,39+2*y,2,2,FOCUS);}   /* the font has no "<" */
        text_center(39,snake_mazes[snake.maze],INK,2);
        text(8,60,"BEST",MUTED);snake_number(38,60,globals.snake_best[snake.maze],SNAKE_BONUS,0);
        text(8,71,"PRESS:PLAY",INK);text(152-59,71,"FOOT:EXIT",MUTED);
        return;
    }
    snake_number(3,0,snake.score,INK,0);
    text(107,0,"BEST",MUTED);snake_number(157,0,globals.snake_best[snake.maze]>snake.score?globals.snake_best[snake.maze]:snake.score,MUTED,1);
    if(snake.bonus!=SNAKE_NONE)rect(50,2,(int)snake.bonus_left,3,SNAKE_BONUS);   /* the time left for the bonus */
    snake_field();
    if(snake.state==SNAKE_PAUSE)snake_panel("PAUSE",FOCUS);
    else if(snake.state==SNAKE_OVER)snake_panel(snake.won?"YOU WIN":"GAME OVER",snake.won?SNAKE_BODY:SNAKE_CRASH);
}
#endif
