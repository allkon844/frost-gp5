/* GLOBAL SETTINGS -> SNAKE, played through the real PARA and footswitch calls. */
#include <stdio.h>
#include <string.h>
#include "firmware/native_link/ctl/nam_storage.h"
#include "test_store.h"
#define FROST_EMPTY_BOOT_CHAIN 1
#include "host.c"
#include "flash_pieces.h"
static unsigned bad;static const char *dir;
static void check(const char *w,int ok){printf("%-74s %s\n",w,ok?"ok":"FAIL");bad|=!ok;}
static void settle(void){unsigned i,k=0;for(i=0;i<3000 && k<4;++i){ge_pump(1);(void)ge_paint();k=ge_ready()?k+1:0;}if(k<4){printf("not idle\n");bad=1;}}
static void snap(const char *name){char p[400];(void)ge_paint();snprintf(p,sizeof p,"%s/k-%s.ppm",dir,name);FILE *f=fopen(p,"wb");fprintf(f,"P6 160 80 255\n");
 for(unsigned i=0;i<12800;++i){unsigned v=pixels[i];uint8_t c[3]={(uint8_t)((v>>11)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(c,1,3,f);}fclose(f);if(bad_blit){printf("drew outside the screen\n");bad=1;}}
static void menu(void){int i;for(i=0;i<8 && ge_view()!=0;++i)ge_foot();ge_long_press();for(i=0;i<9 && settings_row!=SET_SNAKE;++i)ge_turn(1);}
static int sound(void)   /* the snake, the walls and the map agree */
{
 static uint8_t seen[SNAKE_CELLS];unsigned i,n=0;memset(seen,0,sizeof seen);
 if(snake.count<4u || snake.count>SNAKE_CELLS)return 0;
 for(i=0;i<snake.count;++i){unsigned c=snake_cell(i);if(c>=SNAKE_CELLS || seen[c] || snake.solid[c]!=2u)return 0;seen[c]=1;if(i && !snake_joint(c,snake_cell(i-1u)))return 0;}
 for(i=0;i<SNAKE_CELLS;++i){n+=snake.solid[i]==2u;if((snake.solid[i]==1u)!=(snake_wall(snake.maze,(int)(i%SNAKE_W),(int)(i/SNAKE_W))!=0))return 0;}
 return n==snake.count && (snake.food==SNAKE_NONE || !snake.solid[snake.food]) && (snake.bonus==SNAKE_NONE || (!snake.solid[snake.bonus] && snake.bonus!=snake.food));
}
/* the way to the food by breadth first; else any free neighbour. Returns the direction */
static unsigned think(void)
{
 static uint16_t q[SNAKE_CELLS];static uint8_t from[SNAKE_CELLS];unsigned a=0,b=0,d,c,want=snake.bonus!=SNAKE_NONE?snake.bonus:snake.food;
 memset(from,255,sizeof from);q[b++]=(uint16_t)want;from[want]=4;
 while(a<b){c=q[a++];for(d=0;d<4u;++d){unsigned t=snake_step_from(c,d);if(t==snake_cell(0) && d!=snake.dir)return d^2u;if(from[t]==255u && !snake.solid[t]){from[t]=(uint8_t)d;q[b++]=(uint16_t)t;}}}
 for(d=0;d<3u;++d){unsigned t=(snake.dir+(d==2u?3u:d))&3u;if(!snake.solid[snake_step_from(snake_cell(0),t)])return t;}
 return snake.dir;
}
static void steer(unsigned want){unsigned r=(want-snake.dir)&3u;if(r==1u)ge_turn(1);else if(r==3u)ge_turn(-1);}
static void step(void){now=snake.next;(void)ge_paint();}
int main(int c,char **v)
{
 unsigned i,m,calls,mask;FILE *h=fopen(v[1],"rb");(void)c;ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);dir=v[3];
 ge_init();host_load_budget=211000u;settle();settle();
 menu();check("SNAKE is in GLOBAL SETTINGS",view==SETTINGS && settings_menu==SM_TOP && settings_row==SET_SNAKE);snap("menu");
 ge_press();check("a press opens it",view==SNAKE && snake.state==SNAKE_TITLE);snap("title");
 for(i=1;i<SNAKE_MAZES;++i){char n[9]="title-0";ge_turn(1);n[6]=(char)('0'+i);snap(n);}ge_turn(1);check("PARA picks the maze, round again",snake.maze==0);
 for(i=0,mask=0;i<9;++i)mask|=ge_actual_enabled(i)<<i;calls=ge_mutations();
 ge_press();check("a press starts",snake.state==SNAKE_PLAY && sound());
 now+=300;(void)ge_paint();check("the snake waits a moment at the start",snake_cell(0)==4u*SNAKE_W+6u);
 step();check("then moves right",snake_cell(0)==4u*SNAKE_W+7u);
 snake.food=0;ge_turn(1);step();check("clockwise: down",snake_cell(0)==5u*SNAKE_W+7u);
 ge_turn(1);step();check("clockwise again: left",snake_cell(0)==5u*SNAKE_W+6u);
 ge_turn(-1);ge_turn(1);ge_turn(-1);ge_turn(1);check("three turns wait at most",snake.queued==3u);step();step();step();step();step();check("each is taken on its own step",sound() && snake.state==SNAKE_PLAY);
 ge_press();i=snake_cell(0);now+=60000;(void)ge_paint();check("a press pauses",snake.state==SNAKE_PAUSE && snake_cell(0)==i);snap("pause");
 ge_press();step();check("and a press goes on",snake.state==SNAKE_PLAY && snake_cell(0)!=i);
 for(i=0;i<40u;++i){steer(3);step();}check("the edge without a wall wraps round",snake.state==SNAKE_PLAY && sound());
 ge_foot();check("the footswitch leaves to the menu",view==SETTINGS && settings_row==SET_SNAKE);
 ge_press();ge_press();for(i=0;i<9u && snake.state==SNAKE_PLAY;++i){snake.food=0;snake.grow=9;ge_turn(1);step();}
 check("biting itself ends the game",snake.state==SNAKE_OVER && sound());snap("over");
 fw_para_push();fw_para_release();check("not started again by a press meant for the lost game",snake.state==SNAKE_OVER);
 now+=800;ge_press();check("a press later plays again",snake.state==SNAKE_PLAY && !snake.score);
 {   /* many whole games in every maze */
  unsigned best[SNAKE_MAZES]={0},ok=1,most=0,bonus=0;unsigned long steps=0;
  for(m=0;m<SNAKE_MAZES;++m){unsigned g;for(g=0;g<150u;++g){unsigned was;
   menu();ge_press();while(snake.maze!=m)ge_turn(1);now+=g*7u;ge_press();if(m && !g)check("walls: the start is free",sound());
   for(i=0;i<20000u && snake.state==SNAKE_PLAY;++i){was=snake.score;steer(think());step();++steps;ok&=(unsigned)sound();bonus+=snake.score-was>10u;
    if(!g && i==(m?90u:260u)){char n[9]="play-0";n[5]=(char)('0'+m);snap(n);}if(!ge_screen_is_frame())ok=0;}
   if(snake.state!=SNAKE_OVER)ok=0;if(snake.score>best[m])best[m]=snake.score;if(snake.count>most)most=snake.count;
   if(globals.snake_best[m]!=best[m] && globals.snake_best[m]<best[m])ok=0;}}
  printf("   %lu steps, longest snake %u, %u bonuses, best %u %u %u %u\n",steps,most,bonus,best[0],best[1],best[2],best[3]);
  check("600 games: snake, walls, food and screen always agree",ok && most>40u && bonus>20u);snap("record");
 }
 {   /* a full field, and one too fast to be real */
  now+=800;menu();ge_press();while(snake.maze)ge_turn(1);ge_press();for(i=0;i<SNAKE_CELLS;++i)snake.solid[i]=2u;
  snake.count=SNAKE_CELLS-1u;snake.head=SNAKE_CELLS-2u;{unsigned r;for(r=0;r<SNAKE_H;++r)for(i=0;i<SNAKE_W;++i)snake.body[r*SNAKE_W+i]=(uint16_t)(r*SNAKE_W+(r&1u?SNAKE_W-1u-i:i));}
  snake.food=snake.body[SNAKE_CELLS-1u];snake.solid[snake.food]=0;snake.dir=2u;snake.grow=1u;snake.queued=0;step();check("a full field is won",snake.state==SNAKE_OVER && snake.won && snake.count==SNAKE_CELLS);snap("won");
  snake.eaten=1000u;check("the speed has a limit",snake_period()==100u);
 }
 {unsigned now_mask=0;for(i=0;i<9;++i)now_mask|=ge_actual_enabled(i)<<i;check("the DSP heard nothing of it: no block switched or changed",now_mask==mask && ge_mutations()==calls && !ge_faults());}
 {   /* the best scores survive power off, and only their own bytes change */
  unsigned best[SNAKE_MAZES];static uint8_t was[64],keep[sizeof host_files];uint32_t d;unsigned other=0;globals.snake_best[2]=54321u;memcpy(best,globals.snake_best,sizeof best);settings_dirty=1;
  for(i=0;i<8 && ge_view()!=0;++i)ge_foot();for(i=0;i<20;++i)settle();d=globals_record();check("leaving the menu saves them",d!=0);
  for(i=0;i<64u;++i)was[i]=FROST_FILE_AT(d)[i];memcpy(keep,host_files,sizeof keep);ge_init();host_load_budget=211000u;check("  (gone after a restart with empty flash)",!globals.snake_best[2]);
  memcpy(host_files,keep,sizeof keep);++files_epoch;fw_init();fw_dsp_ready();settle();check("they are read back",!memcmp(best,globals.snake_best,sizeof best));
  for(i=34;i<52u;++i)other|=was[i];check("the other spare bytes stay zero",!other);
 }
 printf("%s\n",bad?"FAILED":"PASSED");return bad;
}
