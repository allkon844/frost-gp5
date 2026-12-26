/* Metronome screen (Global settings -> METRO). Screen and controls only; the click sound is not wired yet.
 * PARA turn: move between the fields, or change the value being edited. PARA press: PLAY/STOP, TAP, or
 * enter / save an edit. PARA hold (BEAT edit): beat on/off. Footswitch: cancel an edit, else leave.
 * The click is mixed into the playback block the controller sends to the DSP, so it is heard after the
 * effects and keeps going on other screens. The tuner silences it. */
#ifndef FROST_METRONOME_H
#define FROST_METRONOME_H
#include "metronome_wood.h"
#define METRO_BPM_MIN 30u
#define METRO_BPM_MAX 300u
#define METRO_HOLD_MS 600u
#define METRO_TAP_TIMEOUT_MS 3000u   /* a 30 BPM tap gap is 2000 ms */
#define METRO_ON COLOR(96,236,255)     /* the active field */
#define METRO_OFF COLOR(36,132,170)    /* the other fields */
#define METRO_EDIT COLOR(10,48,68)     /* fill of the field being edited */
enum { METRO_PLAY, METRO_TAP, METRO_BPM, METRO_VOL, METRO_BEAT, METRO_SMPL, METRO_FIELDS };
static unsigned metro_on,metro_bpm=120u,metro_vol=80u,metro_beats=15u,metro_focus,metro_editing,metro_slot,metro_saved;
static unsigned metro_down,metro_taps,metro_tap_at;
static uint32_t metro_down_ms,metro_tap_ms[5],metro_turn_ms;
static int metro_turn_dir,metro_turn_run;

#ifdef FROST_USB_AUDIO
#define METRO_PERIOD (48000u*60u)     /* one beat: a sample adds the BPM, so the tempo never drifts */
static inline __attribute__((always_inline)) int16_t metro_saturate(int32_t v){return (int16_t)(v>32767?32767:v<-32768?-32768:v);}
/* One block of 64 stereo frames (left in the low half), from the link interrupt. */
static __attribute__((noinline,used)) void metro_mix(int32_t *block)   /* runs from RAM (build_native_frost.py, HOT) */
{
    static uint32_t phase,beat,at=METRO_WOOD_FRAMES;static unsigned running;
    unsigned i;int32_t gain;
    if(!metro_on || view==TUNER){running=0;at=METRO_WOOD_FRAMES;return;}
    if(!running){running=1;phase=METRO_PERIOD;beat=3u;}        /* PLAY starts on beat 1, at once */
    gain=(int32_t)(metro_vol*metro_vol*32768u/10000u);          /* squared: an even-sounding knob */
    for(i=0;i<64u;++i,phase+=metro_bpm){
        if(phase>=METRO_PERIOD){phase-=METRO_PERIOD;beat=(beat+1u)&3u;if(metro_beats&(1u<<beat))at=0;}
        if(at<METRO_WOOD_FRAMES){
            uint32_t w=(uint32_t)block[i];int32_t c=(metro_wood[at++]*gain)>>15;
            block[i]=(int32_t)((uint32_t)(uint16_t)metro_saturate((int16_t)w+c)|
                               ((uint32_t)(uint16_t)metro_saturate((int16_t)(w>>16)+c)<<16));
        }
    }
}
#endif

static void metro_open(void){metro_focus=METRO_PLAY;metro_editing=0;metro_down=0;metro_taps=0;}

static unsigned *metro_value(void)
{return metro_focus==METRO_BPM?&metro_bpm:metro_focus==METRO_VOL?&metro_vol:&metro_beats;}

/* Tempo from the average gap of the last (up to four) taps. */
static void metro_tap(uint32_t now)
{
    unsigned i;uint32_t gap;
    if(metro_taps && (uint32_t)(now-metro_tap_ms[metro_tap_at])>METRO_TAP_TIMEOUT_MS)metro_taps=0;
    metro_tap_at=(metro_tap_at+1u)%5u;metro_tap_ms[metro_tap_at]=now;
    if(metro_taps<5u)++metro_taps;
    if(metro_taps<2u)return;
    gap=(now-metro_tap_ms[(metro_tap_at+6u-metro_taps)%5u])/(metro_taps-1u);
    if(!gap)return;
    i=(unsigned)((60000u+gap/2u)/gap);
    metro_bpm=i<METRO_BPM_MIN?METRO_BPM_MIN:i>METRO_BPM_MAX?METRO_BPM_MAX:i;
}

static void metro_click_para(uint32_t now)
{
    if(metro_focus==METRO_PLAY)metro_on=!metro_on;
    else if(metro_focus==METRO_TAP)metro_tap(now);
    else if(metro_editing)metro_editing=0;             /* save */
    else {metro_editing=1;metro_slot=0;if(metro_focus!=METRO_SMPL)metro_saved=*metro_value();}
}
/* In BEAT edit a press is decided on release (short: save) or after the hold time (beat on/off). */
static void metro_push(uint32_t now)
{
    if(metro_focus==METRO_BEAT && metro_editing){metro_down=1;metro_down_ms=now;return;}
    metro_click_para(now);
}
static int metro_tick(uint32_t now)
{
    if(!metro_down || (uint32_t)(now-metro_down_ms)<METRO_HOLD_MS)return 0;
    metro_down=0;metro_beats^=1u<<metro_slot;return 1;
}
static void metro_release(uint32_t now)
{
    if(!metro_down || metro_tick(now))return;
    metro_down=0;metro_editing=0;
}
static void metro_turn(int detents,uint32_t now)
{
    int dir=detents>0?1:-1,v;
    if(!metro_editing){metro_focus=(unsigned)(((int)metro_focus+detents%METRO_FIELDS+METRO_FIELDS)%METRO_FIELDS);return;}
    if(metro_focus==METRO_BEAT){metro_down=0;metro_slot=(unsigned)(((int)metro_slot+detents%4+4)%4);return;}
    if(metro_focus==METRO_SMPL)return;                  /* one sound so far */
    /* turned fast (third report or later, each under 90 ms after the one before): 10 a step */
    metro_turn_run=now-metro_turn_ms<90u && dir==metro_turn_dir?metro_turn_run+1:1;
    metro_turn_ms=now;metro_turn_dir=dir;
    v=(int)*metro_value()+detents*(metro_turn_run>=3?10:1);
    if(metro_focus==METRO_BPM)metro_bpm=v<(int)METRO_BPM_MIN?METRO_BPM_MIN:v>(int)METRO_BPM_MAX?METRO_BPM_MAX:(unsigned)v;
    else metro_vol=v<0?0u:v>100?100u:(unsigned)v;
}
/* The footswitch: 1 = it cancelled an edit, 0 = leave the screen. */
static int metro_cancel(void)
{
    if(!metro_editing)return 0;
    if(metro_focus!=METRO_SMPL)*metro_value()=metro_saved;
    metro_editing=0;metro_down=0;return 1;
}

static uint16_t metro_box(unsigned field,int x,int y,int w,int h)
{
    int on=metro_focus==field;uint16_t c=on?METRO_ON:METRO_OFF;
    round_box(x,y,w,h,3,on && metro_editing?METRO_EDIT:BG,c);
    if(on)round_box(x+1,y+1,w-2,h-2,2,metro_editing?METRO_EDIT:BG,c);   /* a two-pixel frame */
    return c;
}
/* The tempo in tall digits: each font pixel 3 wide, 4 high. */
static void metro_digits(int x,int y,const char *s,uint16_t color)
{
    for(;*s;++s,x+=18){unsigned col,row,c=(unsigned char)*s;
        for(col=0;col<5;++col)for(row=0;row<7;++row)if(frost_font[c-32][col]&(1u<<row))rect(x+(int)col*3,y+(int)row*4,3,4,color);}
}
static void metro_render(void)
{
    char buf[12];uint16_t c;unsigned i;int j;
    /* title bar with a tab in the middle */
    rect(0,0,160,3,METRO_ON);
    for(j=0;j<10;++j)rect(38+j,3+j,84-2*j,1,METRO_ON);
    text(54,3,"METRONOME",BG);
    rect(0,6,36,1,METRO_ON);rect(124,6,36,1,METRO_ON);
    rect(16,9,24,1,METRO_OFF);rect(120,9,24,1,METRO_OFF);

    c=metro_box(METRO_PLAY,12,14,46,13);
    if(metro_on){rect(19,18,5,5,c);text(29,17,"STOP",c);}
    else {for(j=0;j<4;++j)rect(19+j,17+j,1,7-2*j,c);text(29,17,"PLAY",c);}
    c=metro_box(METRO_TAP,102,14,30,13);text(108,17,"TAP",c);

    c=metro_box(METRO_BPM,1,29,68,50);
    *number(buf,metro_bpm)=0;
    metro_digits(35-(int)length(buf)*9+1,34,buf,c);
    line(6,43,4,47,c);line(4,47,6,51,c);line(63,43,65,47,c);line(65,47,63,51,c);
    text(26,68,"BPM",c);

    c=metro_box(METRO_VOL,72,29,87,17);
    text(76,34,"VOL:",c);*number(buf,metro_vol)=0;text(100,34,buf,c);
    round_box(120,33,37,9,2,BG,c);
    for(i=0;i<8;++i)if(metro_vol*8u>i*100u)rect(123+(int)i*4,35,3,5,c);

    c=metro_box(METRO_BEAT,72,46,87,16);
    text(76,50,"BEAT:",c);
    for(i=0;i<4;++i){
        int x=107+(int)i*12;
        /* while editing only the selected beat is lit */
        uint16_t b=metro_focus==METRO_BEAT && metro_editing && i!=metro_slot?METRO_OFF:c;
        rect(x,49,1,10,b);rect(x,49,3,1,b);rect(x,58,3,1,b);
        rect(x+9,49,1,10,b);rect(x+7,49,3,1,b);rect(x+7,58,3,1,b);
        if(metro_beats&(1u<<i))rect(x+3,51,4,6,b);
    }

    c=metro_box(METRO_SMPL,72,62,87,17);
    text(76,67,"SMPL:WOOD",c);
    line(148,68,151,65,c);line(151,65,154,68,c);line(148,73,151,76,c);line(151,76,154,73,c);
}
#endif
