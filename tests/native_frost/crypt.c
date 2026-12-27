/* GLOBAL SETTINGS -> CRYPT, played through the real PARA and footswitch calls. */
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
static void snap(const char *name){char p[400];(void)ge_paint();snprintf(p,sizeof p,"%s/c-%s.ppm",dir,name);FILE *f=fopen(p,"wb");fprintf(f,"P6 160 80 255\n");
 for(unsigned i=0;i<12800;++i){unsigned v=pixels[i];uint8_t c[3]={(uint8_t)((v>>11)*255/31),(uint8_t)(((v>>5)&63)*255/63),(uint8_t)((v&31)*255/31)};fwrite(c,1,3,f);}fclose(f);if(bad_blit){printf("drew outside the screen\n");bad=1;}}
static void menu(void){int i;now+=2000;if(foot_state){fw_foot_release();now+=100;}if(view==CRYPT){fw_para_push();now+=1000;(void)ge_paint();fw_para_release();}for(i=0;i<8 && ge_view()!=0;++i){ge_foot();now+=800;}ge_long_press();for(i=0;i<9 && settings_row!=SET_CRYPT;++i)ge_turn(1);}
static void frame(void){now+=CRYPT_STEP_MS;(void)ge_paint();}
static void walk(int on){if(on && !foot_state)fw_foot();else if(!on && foot_state)fw_foot_release();}
static void tap(void){fw_para_push();fw_para_release();}
static int aim(int tx,int ty)   /* a detent toward a point; the angle left */
{
 int a,best=0;long m=-(1L<<60);for(a=0;a<1024;a+=8){long v=(long)crypt_cos(a)*(tx-crypt.x)+(long)crypt_sin(a)*(ty-crypt.y);if(v>m){m=v;best=a;}}
 a=((best-crypt.angle-crypt.turn+512)&1023)-512;if(a>18)fw_para_turn((a+18)/36);else if(a<-18)fw_para_turn(-((-a+18)/36));return a<0?-a:a;
}
static unsigned path(int gx,int gy,int *nx,int *ny)   /* the next cell on the way */
{
 static int16_t d[256];static uint8_t q[256];unsigned a=0,b=0;int k,x=crypt.x>>8,y=crypt.y>>8;static const int ox[4]={1,-1,0,0},oy[4]={0,0,1,-1};
 memset(d,255,sizeof d);d[gy*16+gx]=0;q[b++]=(uint8_t)(gy*16+gx);
 while(a<b){int c=q[a++];for(k=0;k<4;++k){int u=c%16+ox[k],v=c/16+oy[k];if(!crypt_wall(u,v) && d[v*16+u]<0){d[v*16+u]=(int16_t)(d[c]+1);q[b++]=(uint8_t)(v*16+u);}}}
 *nx=gx;*ny=gy;for(k=0;k<4;++k)if(!crypt_wall(x+ox[k],y+oy[k]) && d[(y+oy[k])*16+x+ox[k]]>=0 && d[(y+oy[k])*16+x+ox[k]]<d[y*16+x]){*nx=x+ox[k];*ny=y+oy[k];return 1;}
 return d[y*16+x]>=0;
}
static void bot(void)   /* one frame of play */
{
 unsigned i,foe=99;int near=6*256,nx,ny,gx=14,gy=14,a;
 for(i=0;i<crypt.count;++i){const CryptThing *t=&crypt.things[i];int f=crypt_far(t->x-crypt.x,t->y-crypt.y);if(!t->hp)continue;
  if(t->kind==CRYPT_KEY || (crypt.health<60u && t->kind==CRYPT_HEART && gx==14 && gy==14)){gx=t->x>>8;gy=t->y>>8;}
  if(crypt_monster(t) && f<near && crypt_sees(crypt.x,crypt.y,t->x,t->y)){near=f;foe=i;}}
 if(foe!=99){walk(0);if(aim(crypt.things[foe].x,crypt.things[foe].y)<40 && !crypt.turn && !crypt.cool)tap();return;}
 if((crypt.x>>8)==gx && (crypt.y>>8)==gy && gx==14 && gy==14){a=aim(crypt.x+512,14*256+128);walk(a<80);return;}
 (void)path(gx,gy,&nx,&ny);a=aim(nx*256+128,ny*256+128);walk(a<70);
}
static int sound(void){unsigned i;if(crypt.health>100u || crypt.ammo>99u || crypt_blocked(crypt.x,crypt.y,CRYPT_RADIUS))return 0;
 for(i=0;i<crypt.count;++i)if(crypt_wall(crypt.things[i].x>>8,crypt.things[i].y>>8))return 0;return 1;}
int main(int c,char **v)
{
 unsigned i,mask,calls,ok=1,kills=0;int x;FILE *h=fopen(v[1],"rb");(void)c;ts_capn=(unsigned)fread(ts_cap,1,sizeof ts_cap,h);fclose(h);dir=v[3];
 ge_init();host_load_budget=211000u;settle();settle();
 menu();check("CRYPT is in GLOBAL SETTINGS",view==SETTINGS && settings_row==SET_CRYPT);snap("menu");
 ge_press();check("a press opens it",view==CRYPT && crypt.state==CRYPT_TITLE);snap("title");
 ge_foot();check("the footswitch leaves the title",view==SETTINGS && settings_row==SET_CRYPT);now+=100;
 for(i=0,mask=0;i<9;++i)mask|=ge_actual_enabled(i)<<i;calls=ge_mutations();
 ge_press();ge_press();check("a press starts",crypt.state==CRYPT_PLAY && sound());snap("start");
 x=crypt.x;now+=100;fw_foot();for(i=0;i<5;++i)frame();check("the footswitch held down walks",crypt.x>x && view==CRYPT);
 fw_foot_release();x=crypt.x;for(i=0;i<5;++i)frame();check("and let go, stops",crypt.x==x);
 fw_para_turn(2);for(i=0;i<20;++i)frame();check("PARA turns right",crypt.angle==72);fw_para_turn(-4);for(i=0;i<20;++i)frame();check("and left",crypt.angle==1024-72);
 i=crypt.ammo;tap();check("a press shoots",crypt.ammo==i-1u && view==CRYPT);tap();snap("shot");check("not faster than the wand",crypt.ammo==i-1u);
 now+=100;fw_para_push();for(i=0;i<30u && view==CRYPT;++i)frame();check("PARA held leaves",view==SETTINGS && i>=17u);fw_para_release();check("  and its release does nothing",view==SETTINGS);
 {   /* every angle and place: no picture outside the screen, no wall missed */
  ge_press();now+=50;ge_press();for(crypt.level=0;crypt.level<CRYPT_LEVELS;++crypt.level)for(i=0;i<256u;++i)if(!crypt_wall((int)(i%16u),(int)(i/16u))){unsigned a;
   for(a=0;a<1024u;a+=37u){unsigned k;crypt.x=(int)(i%16u)*256+(a&1u?61:195);crypt.y=(int)(i/16u)*256+(a&2u?61:195);crypt.angle=(int)a;crypt_walls();crypt_things();for(k=0;k<160u;++k)ok&=crypt.depth[k]>=16u && crypt.depth[k]<24u*256u;}}
  check("any place, any angle: every ray ends at a wall",ok);
 }
 {   /* whole games */
  unsigned g,done=0,died=0,most=0,shots=0;unsigned long steps=0;char n[16];
  for(g=0;g<30u;++g){
   menu();ge_press();now+=50+g*13u;ge_press();
   for(i=0;i<40000u && crypt.state!=CRYPT_DEAD && crypt.level<8u;++i){
    if(crypt.state==CRYPT_NEXT){if(!g && !done)snap("next");++done;walk(0);now+=800;tap();continue;}
    {unsigned was=crypt.left_total;bot();frame();if(crypt.left_total<was)++kills;}
    ++steps;ok&=(unsigned)sound();
    if(!g && shots<12u && crypt.state==CRYPT_PLAY && (i%45u==20u || (crypt.flash==3u))){snprintf(n,sizeof n,"play%u",shots++);snap(n);}
   }
   if(i>=40000u){printf("   stuck: game %u level %u key %u at %d,%d\n",g,crypt.level,crypt.key,crypt.x>>8,crypt.y>>8);ok=0;}
   if(crypt.level>most)most=crypt.level;if(crypt.state==CRYPT_DEAD){if(!died++)snap("dead");}
   if(g==20u)check("the best score is kept",crypt.best>0u);
  }
  printf("   30 games, %lu steps, %u levels done, %u kills, %u deaths, furthest level %u\n",steps,done,kills,died,most+1u);
  check("every map can be finished, and the state stays sound",ok && most>=CRYPT_LEVELS);
 }
 {   /* standing still among them ends the game */
  menu();ge_press();now+=50;ge_press();crypt.x=7*256;crypt.y=2*256+128;for(i=0;i<4000u && crypt.state==CRYPT_PLAY;++i)frame();
  check("a player who only stands loses",crypt.state==CRYPT_DEAD && !crypt.health);snap("dead");tap();check("a press meant for the fight does not close it",crypt.state==CRYPT_DEAD);
  now+=800;tap();check("a later one goes to the title",crypt.state==CRYPT_TITLE);
 }
 {unsigned m=0;for(i=0;i<9;++i)m|=ge_actual_enabled(i)<<i;check("the DSP heard nothing of it: no block switched or changed",m==mask && ge_mutations()==calls && !ge_faults());}
 printf("%s\n",bad?"FAILED":"PASSED");return bad;
}
