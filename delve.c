/* Delvelet - a tiny NetHack-inspired roguelike in C. libc only.
 * Design: data tables for tiles/monsters (new content = new row),
 * flat entity array, banner-separated sections ready to split into files.
 * Build: cc -O2 -std=c99 -Wall -o delve delve.c   Run: ./delve [seed]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#define W 80
#define H 22
#define MAXENT 128

/* ---------- RNG (seedable, xorshift32) ---------- */
static uint32_t rng_state = 1;
static uint32_t rnd(void){ rng_state^=rng_state<<13; rng_state^=rng_state>>17; rng_state^=rng_state<<5; return rng_state; }
static int ri(int n){ return (int)(rnd()%(uint32_t)n); }          /* 0..n-1 */
static int rr(int a,int b){ return a+ri(b-a+1); }                  /* a..b   */

/* ---------- Data tables: extend the game by adding rows ---------- */
enum { T_WALL, T_FLOOR, T_CORR, T_STAIRS, T_SDOOR, T_COUNT };
enum { F_WALK=1, F_OPAQUE=2 };
typedef struct { char glyph; uint8_t flags; } Tile;
static const Tile TILES[T_COUNT] = {
  [T_WALL]   = { '#', F_OPAQUE },
  [T_FLOOR]  = { '.', F_WALK },
  [T_CORR]   = { '#', F_WALK },   /* corridor drawn dim, see draw() */
  [T_STAIRS] = { '>', F_WALK },
  [T_SDOOR]  = { '#', F_OPAQUE }, /* secret door: looks like wall */
};
enum { AI_WANDER, AI_CHASE, AI_FLEE, AI_TRADE };
typedef struct { char glyph; const char *name; int hp, atk, ai, mindepth; char drop; int dropchance; } MonDef; /* drop: item kind, context-specific */
static const MonDef MONS[] = {
  { 'r', "rat",    3, 1, AI_FLEE,  1, 'F', 50 },
  { 'g', "goblin", 6, 2, AI_CHASE,  1, 'W', 30 },
  { 'o', "orc",   10, 3, AI_CHASE,  2, 'W', 45 },
  { 'T', "troll", 20, 5, AI_CHASE,  4, 'A', 40 },
  { 'D', "dragon",40, 8, AI_CHASE,  7, 'P', 80 },
  { 's', "goblin shaman", 8, 3, AI_CHASE, 3, 'S', 60 },
  { 'w', "dark wizard",  14, 5, AI_CHASE, 5, 'S', 60 },
  { 'h', "wandering merchant", 20, 2, AI_TRADE, 1, 0, 0 },
  { 'H', "shopkeeper", 30, 4, AI_TRADE, 1, 0, 0 },
};
#define NMONS (int)(sizeof MONS/sizeof *MONS)

/* Items: new content = new row. kind: W weapon A armor P potion F food S scroll (power=effect id) */
typedef struct { char glyph; const char *name; char kind; int power, mindepth; } ItemDef;
static const ItemDef ITEMS[] = {
  { ')', "dagger",        'W', 2, 1 },
  { ')', "short sword",   'W', 4, 1 },
  { ')', "long sword",    'W', 6, 3 },
  { ')', "battle axe",    'W', 8, 5 },
  { '[', "leather armor", 'A', 1, 1 },
  { '[', "chain mail",    'A', 3, 2 },
  { '[', "plate mail",    'A', 5, 4 },
  { '!', "potion of healing", 'P', 8, 1 },
  { '%', "food ration",   'F', 4, 1 },
  { '?', "scroll of magic mapping", 'S', 1, 1 },
  { '?', "scroll of teleportation", 'S', 2, 1 },
  { '?', "scroll of fireball",      'S', 3, 2 },
  { '%', "rat meat",    'F', 3, 1 },
  { '%', "piece of cheese", 'F', 2, 1 },
};
#define NITEMS (int)(sizeof ITEMS/sizeof *ITEMS)
#define MAXFLOOR 64
typedef struct { int x,y; const ItemDef *def; } FloorItem;

/* ---------- World ---------- */
typedef struct { int x,y,hp,maxhp,atk,arm; const MonDef *def; } Ent; /* def NULL = player */
typedef struct {
  uint8_t map[H][W], seen[H][W], vis[H][W];
  Ent ent[MAXENT]; int nent, depth, turn, over;
  FloorItem floor[MAXFLOOR]; int nfloor;
  const ItemDef *inv[26]; int wielded, worn; /* inv index or -1 */
  int xp, level, gold, cha; /* charisma: minor price factor */
  struct { int x,y,type,known; } traps[24]; int ntraps;
  const ItemDef *wares[8]; int ware_price[8], nwares, trader_idx, greed_pct;
  char msg[128];
} Game;
static Game G;
#define PL (&G.ent[0])

static int inb(int x,int y){ return x>=0&&y>=0&&x<W&&y<H; }
static int walkable(int x,int y){ return inb(x,y)&&(TILES[G.map[y][x]].flags&F_WALK); }
static Ent *ent_at(int x,int y){
  for(int i=0;i<G.nent;i++) if(G.ent[i].hp>0&&G.ent[i].x==x&&G.ent[i].y==y) return &G.ent[i];
  return NULL;
}
static void say(const char *fmt, const char *a){ snprintf(G.msg,sizeof G.msg,fmt,a); }

/* ---------- Generation: rooms + L corridors ---------- */
typedef struct { int x,y,w,h,cx,cy; } Room;
static void carve_h(int x0,int x1,int y){ for(int x=x0<x1?x0:x1;x<=(x0<x1?x1:x0);x++) if(G.map[y][x]==T_WALL) G.map[y][x]=T_CORR; }
static void carve_v(int y0,int y1,int x){ for(int y=y0<y1?y0:y1;y<=(y0<y1?y1:y0);y++) if(G.map[y][x]==T_WALL) G.map[y][x]=T_CORR; }
static void gen(int depth){
  memset(G.map,T_WALL,sizeof G.map); memset(G.seen,0,sizeof G.seen);
  Room rooms[16]; int nr=0;
  for(int tries=0;tries<200&&nr<12;tries++){
    Room r={ rr(1,W-12), rr(1,H-7), rr(4,10), rr(3,5), 0,0 };
    r.cx=r.x+r.w/2; r.cy=r.y+r.h/2; int ok=1;
    for(int i=0;i<nr;i++){ Room *o=&rooms[i];
      if(r.x<o->x+o->w+1&&r.x+r.w+1>o->x&&r.y<o->y+o->h+1&&r.y+r.h+1>o->y) ok=0; }
    if(!ok) continue;
    for(int y=r.y;y<r.y+r.h;y++) for(int x=r.x;x<r.x+r.w;x++) G.map[y][x]=T_FLOOR;
    if(nr){ Room *p=&rooms[nr-1]; carve_h(p->cx,r.cx,p->cy); carve_v(p->cy,r.cy,r.cx); }
    rooms[nr++]=r;
  }
  PL->x=rooms[0].cx; PL->y=rooms[0].cy;
  G.map[rooms[nr-1].cy][rooms[nr-1].cx]=T_STAIRS;
  G.nent=1;
  int want=rr(4,7)+depth;
  for(int i=0;i<want&&G.nent<MAXENT;i++){
    const MonDef *d; int guard=0;
    do{ d=&MONS[ri(NMONS)]; }while(d->mindepth>depth&&++guard<50);
    if(d->mindepth>depth) d=&MONS[0];
    Room *r=&rooms[rr(1,nr-1>0?nr-1:0)];
    int x=rr(r->x,r->x+r->w-1), y=rr(r->y,r->y+r->h-1);
    if(ent_at(x,y)||!walkable(x,y)) continue;
    Ent *e=&G.ent[G.nent++];
    e->x=x; e->y=y; e->hp=e->maxhp=d->hp+depth-1; e->atk=d->atk; e->arm=0; e->def=d;
  }
  G.nfloor=0;
  for(int i=0;i<rr(3,6)&&G.nfloor<MAXFLOOR;i++){
    const ItemDef *d; int guard=0;
    do{ d=&ITEMS[ri(NITEMS)]; }while((d->mindepth>depth||(d->kind=='S'&&ri(100)>=2)||strstr(d->name,"rat meat")||strstr(d->name,"cheese"))&&++guard<50);
    if(d->mindepth>depth) continue;
    Room *r=&rooms[ri(nr)];
    int x=rr(r->x,r->x+r->w-1), y=rr(r->y,r->y+r->h-1);
    if(!walkable(x,y)) continue;
    G.floor[G.nfloor].x=x; G.floor[G.nfloor].y=y; G.floor[G.nfloor].def=d; G.nfloor++;
  }
  if(ri(100)<45&&G.nent<MAXENT){ /* a merchant haunts ~half the levels */
    Room *r=&rooms[ri(nr)]; int x=rr(r->x,r->x+r->w-1), y=rr(r->y,r->y+r->h-1);
    if(walkable(x,y)&&!ent_at(x,y)){ Ent *e=&G.ent[G.nent++];
      const MonDef *d=&MONS[NMONS-1-(ri(100)<40)]; /* 40% proper shopkeeper */
      e->x=x; e->y=y; e->hp=e->maxhp=d->hp; e->atk=d->atk; e->arm=2; e->def=d; }
  }
  G.ntraps=0;
  for(int i=0;i<rr(2,4)+depth/2&&G.ntraps<24;i++){
    Room *r=&rooms[ri(nr)]; int x=rr(r->x,r->x+r->w-1), y=rr(r->y,r->y+r->h-1);
    if(G.map[y][x]!=T_FLOOR||ent_at(x,y)) continue;
    G.traps[G.ntraps].x=x; G.traps[G.ntraps].y=y;
    G.traps[G.ntraps].type=ri(3); G.traps[G.ntraps].known=0; G.ntraps++;
  }
  for(int i=0;i<rr(1,3);i++){ /* secret doors in corridor walls */
    int x=rr(1,W-2), y=rr(1,H-2);
    if(G.map[y][x]==T_WALL&&
       ((walkable(x-1,y)&&walkable(x+1,y))||(walkable(x,y-1)&&walkable(x,y+1))))
      G.map[y][x]=T_SDOOR;
  }
  { /* connectivity guarantee: stairs reachable from spawn, else carve */
    static uint8_t reach[H][W]; memset(reach,0,sizeof reach);
    int qx[W*H],qy[W*H],qh=0,qt=0;
    qx[qt]=PL->x; qy[qt]=PL->y; qt++; reach[PL->y][PL->x]=1;
    const int dxs[4]={1,-1,0,0},dys[4]={0,0,1,-1};
    while(qh<qt){ int x=qx[qh],y=qy[qh]; qh++;
      for(int k=0;k<4;k++){ int nx=x+dxs[k],ny=y+dys[k];
        if(walkable(nx,ny)&&!reach[ny][nx]){ reach[ny][nx]=1;
          qx[qt]=nx; qy[qt]=ny; qt++; } } }
    int sx=rooms[nr-1].cx, sy=rooms[nr-1].cy;
    if(!reach[sy][sx]){ int x=PL->x,y=PL->y;
      while(x!=sx){ x+=(sx>x)-(sx<x);
        if(G.map[y][x]==T_WALL||G.map[y][x]==T_SDOOR) G.map[y][x]=T_CORR; }
      while(y!=sy){ y+=(sy>y)-(sy<y);
        if(G.map[y][x]==T_WALL||G.map[y][x]==T_SDOOR) G.map[y][x]=T_CORR; }
      G.map[sy][sx]=T_STAIRS; }
  }
  G.nwares=0; G.trader_idx=-1;
  G.depth=depth;
}

/* ---------- FOV: radius + line-of-sight (Bresenham) ---------- */
static int los(int x0,int y0,int x1,int y1){
  int dx=abs(x1-x0), dy=-abs(y1-y0), sx=x0<x1?1:-1, sy=y0<y1?1:-1, err=dx+dy;
  for(;;){ if(x0==x1&&y0==y1) return 1;
    if(!(x0==PL->x&&y0==PL->y)&&(TILES[G.map[y0][x0]].flags&F_OPAQUE)) return 0;
    int e2=2*err; if(e2>=dy){err+=dy;x0+=sx;} if(e2<=dx){err+=dx;y0+=sy;} }
}
static void fov(void){
  memset(G.vis,0,sizeof G.vis);
  for(int y=0;y<H;y++) for(int x=0;x<W;x++){
    int dx=x-PL->x, dy=y-PL->y;
    if(dx*dx+dy*dy<=64&&los(PL->x,PL->y,x,y)){ G.vis[y][x]=1; G.seen[y][x]=1; }
  }
}

/* ---------- Drops: context-specific loot (scrolls only from casters) ---------- */
static void maybe_drop(Ent *e){
  if(!e->def) return;
  int gold=rr(0,e->def->hp+e->def->atk*3+G.depth*2); /* richer prey, richer purse */
  if(gold>0){ G.gold+=gold;
    snprintf(G.msg,sizeof G.msg,"You loot %d gold from the %s.",gold,e->def->name); }
  if(!e->def->drop||G.nfloor>=MAXFLOOR) return;
  if(ri(100)>=e->def->dropchance) return;
  const ItemDef *pool[16]; int n=0;
  for(int i=0;i<NITEMS;i++)
    if(ITEMS[i].kind==e->def->drop&&ITEMS[i].mindepth<=G.depth) pool[n++]=&ITEMS[i];
  if(!n) return;
  G.floor[G.nfloor].x=e->x; G.floor[G.nfloor].y=e->y;
  G.floor[G.nfloor].def=pool[ri(n)]; G.nfloor++;
}

/* ---------- Combat & actions ---------- */
static void attack(Ent *a, Ent *d){
  const char *an=a->def?a->def->name:"You", *dn=d->def?d->def->name:"you";
  if(ri(100)<25){ snprintf(G.msg,sizeof G.msg,"%s miss%s %s.",an,a->def?"es":"",dn); return; }
  int dmg=rr(1,a->atk)-d->arm; if(dmg<1)dmg=1;
  d->hp-=dmg;
  snprintf(G.msg,sizeof G.msg,"%s hit%s %s for %d.%s",an,a->def?"s":"",dn,dmg,
           d->hp<=0?(d->def?" It dies!":" You die..."):"");
  if(d==PL&&d->hp<=0) G.over=1;
  if(a==PL&&d->def&&d->hp<=0){
    maybe_drop(d);
    int gain=d->def->hp+d->def->atk*2+G.depth;
    G.xp+=gain;
    int need=G.level*20;
    if(G.xp>=need){ G.xp-=need; G.level++; PL->maxhp+=4; PL->hp+=4;
      if(G.level%2==0) PL->atk++;
      if(G.level%3==0) G.cha++;
      snprintf(G.msg,sizeof G.msg,"Welcome to level %d! (+%d XP)",G.level,gain);
    } else snprintf(G.msg,sizeof G.msg,"You kill the %s. (+%d XP)",d->def->name,gain);
  }
}
static int move_or_attack(Ent *e,int dx,int dy){
  int nx=e->x+dx, ny=e->y+dy; Ent *t=ent_at(nx,ny);
  if(t&&t!=e){ if(e==PL&&t->def&&t->def->ai==AI_TRADE){ G.trader_idx=(int)(t-G.ent); return 2; }
    if((e==PL)!=(t==PL)) attack(e,t);
    return 1; }
  if(e==PL&&inb(nx,ny)&&G.map[ny][nx]==T_SDOOR&&ri(3)==0){
    G.map[ny][nx]=T_CORR; say("You find a secret door!",""); return 1; }
  if(walkable(nx,ny)){ e->x=nx; e->y=ny; return 1; }
  return 0;
}
static void ai(Ent *e){
  if(e->def->ai==AI_TRADE) return; /* merchants mind their stall */
  int dx=PL->x-e->x, dy=PL->y-e->y, dist=abs(dx)+abs(dy);
  int sees=dist<=8&&los(e->x,e->y,PL->x,PL->y);
  if(sees&&dist==1){ attack(e,PL); return; }
  int mx=0,my=0;
  if(sees&&e->def->ai==AI_CHASE){ mx=(dx>0)-(dx<0); my=mx?0:(dy>0)-(dy<0); }
  else if(sees&&e->def->ai==AI_FLEE&&e->hp<e->maxhp){ mx=(dx<0)-(dx>0); my=mx?0:(dy<0)-(dy>0); }
  else if(ri(3)==0){ mx=rr(-1,1); my=mx?0:rr(-1,1); }
  if(mx||my) move_or_attack(e,mx,my);
}

/* ---------- Traps & secret doors ---------- */
static void check_trap(void){
  for(int i=0;i<G.ntraps;i++) if(G.traps[i].x==PL->x&&G.traps[i].y==PL->y){
    G.traps[i].known=1;
    if(G.traps[i].type==0){ int d=rr(1,4); PL->hp-=d;
      snprintf(G.msg,sizeof G.msg,"A dart trap hits you for %d!",d); }
    else if(G.traps[i].type==1){ int d=rr(2,6); PL->hp-=d;
      snprintf(G.msg,sizeof G.msg,"You fall into a pit! (-%d HP)",d); }
    else { int x,y,g=0; do{ x=ri(W); y=ri(H); }
      while((!walkable(x,y)||ent_at(x,y))&&++g<500);
      if(g<500){ PL->x=x; PL->y=y; }
      say("A teleport trap zaps you elsewhere!",""); }
    if(PL->hp<=0) G.over=1;
    return;
  }
}
static void search(void){
  int found=0;
  for(int dy=-1;dy<=1;dy++) for(int dx=-1;dx<=1;dx++){
    int x=PL->x+dx, y=PL->y+dy; if(!inb(x,y)) continue;
    if(G.map[y][x]==T_SDOOR&&ri(100)<50){ G.map[y][x]=T_CORR; found=1; }
    for(int i=0;i<G.ntraps;i++)
      if(G.traps[i].x==x&&G.traps[i].y==y&&!G.traps[i].known&&ri(100)<60){
        G.traps[i].known=1; found=1; }
  }
  say(found?"You find something hidden!":"You search, but find nothing.","");
}

/* ---------- Inventory ---------- */
static int inv_free(void){ for(int i=0;i<26;i++) if(!G.inv[i]) return i; return -1; }
static void pickup(void){
  for(int i=0;i<G.nfloor;i++) if(G.floor[i].x==PL->x&&G.floor[i].y==PL->y){
    int s=inv_free(); if(s<0){ say("Your pack is full.",""); return; }
    G.inv[s]=G.floor[i].def;
    snprintf(G.msg,sizeof G.msg,"You pick up a %s (%c).",G.inv[s]->name,'a'+s);
    G.floor[i]=G.floor[--G.nfloor]; return;
  }
  say("Nothing here to pick up.","");
}
static void apply_item(int s){ /* wield/wear/quaff/eat by kind */
  const ItemDef *d=G.inv[s]; if(!d){ say("No such item.",""); return; }
  if(d->kind=='W'){ G.wielded=s; PL->atk=4+d->power;
    snprintf(G.msg,sizeof G.msg,"You wield the %s.",d->name); }
  else if(d->kind=='A'){ G.worn=s; PL->arm=d->power;
    snprintf(G.msg,sizeof G.msg,"You wear the %s.",d->name); }
  else if(d->kind=='P'){ PL->hp+=d->power; if(PL->hp>PL->maxhp)PL->hp=PL->maxhp;
    snprintf(G.msg,sizeof G.msg,"You quaff the %s. (+%d HP)",d->name,d->power);
    G.inv[s]=NULL; }
  else if(d->kind=='S'){
    if(d->power==1){ memset(G.seen,1,sizeof G.seen);
      say("The scroll reveals the whole level!",""); }
    else if(d->power==2){ int x,y,guard=0;
      do{ x=ri(W); y=ri(H); }while((!walkable(x,y)||ent_at(x,y))&&++guard<500);
      if(guard<500){ PL->x=x; PL->y=y; say("You vanish and reappear elsewhere!",""); }
      else say("The scroll fizzles.",""); }
    else if(d->power==3){ Ent *best=NULL; int bd=999;
      for(int i=1;i<G.nent;i++){ Ent *e=&G.ent[i];
        if(e->hp>0&&G.vis[e->y][e->x]){
          int dd=abs(e->x-PL->x)+abs(e->y-PL->y);
          if(dd<bd){ bd=dd; best=e; } } }
      if(best){ int dmg=rr(6,12); best->hp-=dmg;
        snprintf(G.msg,sizeof G.msg,"A fireball engulfs the %s for %d!%s",
          best->def->name,dmg,best->hp<=0?" It dies!":"");
        if(best->hp<=0){ maybe_drop(best); G.xp+=best->def->hp+best->def->atk*2+G.depth; } }
      else say("The fireball finds no target.",""); }
    G.inv[s]=NULL; }
  else if(d->kind=='F'){ PL->hp+=d->power; if(PL->hp>PL->maxhp)PL->hp=PL->maxhp;
    snprintf(G.msg,sizeof G.msg,"You eat the %s. (+%d HP)",d->name,d->power);
    G.inv[s]=NULL; }
}
static void drop_item(int s){
  if(!G.inv[s]||G.nfloor>=MAXFLOOR){ say("Cannot drop that.",""); return; }
  G.floor[G.nfloor].x=PL->x; G.floor[G.nfloor].y=PL->y;
  G.floor[G.nfloor].def=G.inv[s]; G.nfloor++;
  snprintf(G.msg,sizeof G.msg,"You drop the %s.",G.inv[s]->name);
  if(G.wielded==s){ G.wielded=-1; PL->atk=4; }
  if(G.worn==s){ G.worn=-1; PL->arm=1; }
  G.inv[s]=NULL;
}

/* ---------- Save / load (binary, versioned; pointers stored as indices) ---------- */
#define SAVE_MAGIC 0x444C5635u /* "DLV5" */
typedef struct { int x,y,hp,maxhp,atk,arm,defidx; } EntSave;
static int mon_index(const MonDef *d){ return d?(int)(d-MONS):-1; }
static int item_index(const ItemDef *d){ return d?(int)(d-ITEMS):-1; }
static void save_game(void){
  FILE *f=fopen("delve.sav","wb"); if(!f){ say("Cannot write save file.",""); return; }
  uint32_t magic=SAVE_MAGIC; fwrite(&magic,4,1,f);
  fwrite(&rng_state,4,1,f);
  int hdr[9]={G.nent,G.depth,G.turn,G.nfloor,G.wielded,G.xp,G.level,G.gold,G.cha};
  fwrite(hdr,sizeof(int),9,f); fwrite(&G.worn,sizeof(int),1,f);
  fwrite(G.map,1,sizeof G.map,f); fwrite(G.seen,1,sizeof G.seen,f);
  for(int i=0;i<G.nent;i++){ EntSave e={G.ent[i].x,G.ent[i].y,G.ent[i].hp,
    G.ent[i].maxhp,G.ent[i].atk,G.ent[i].arm,mon_index(G.ent[i].def)};
    fwrite(&e,sizeof e,1,f); }
  for(int i=0;i<G.nfloor;i++){ int v[3]={G.floor[i].x,G.floor[i].y,item_index(G.floor[i].def)};
    fwrite(v,sizeof(int),3,f); }
  for(int i=0;i<26;i++){ int v=item_index(G.inv[i]); fwrite(&v,sizeof(int),1,f); }
  fwrite(&G.ntraps,sizeof(int),1,f);
  fwrite(G.traps,sizeof G.traps[0],G.ntraps,f);
  fclose(f); say("Game saved.","");
}
static void rd(void *p,size_t n,FILE *f){ if(fread(p,1,n,f)!=n){} }
static void load_game(void){
  FILE *f=fopen("delve.sav","rb"); if(!f){ say("No save file found.",""); return; }
  uint32_t magic=0; if(fread(&magic,4,1,f)!=1||magic!=SAVE_MAGIC){
    fclose(f); say("Save file is corrupt or from another version.",""); return; }
  rd(&rng_state,4,f);
  int hdr[9]; rd(hdr,sizeof(int)*9,f); rd(&G.worn,sizeof(int)*1,f);
  G.nent=hdr[0]; G.depth=hdr[1]; G.turn=hdr[2]; G.nfloor=hdr[3]; G.wielded=hdr[4];
  G.xp=hdr[5]; G.level=hdr[6]; G.gold=hdr[7]; G.cha=hdr[8]; G.nwares=0; G.trader_idx=-1;
  rd(G.map,sizeof G.map,f); rd(G.seen,sizeof G.seen,f);
  for(int i=0;i<G.nent;i++){ EntSave e; rd(&e,sizeof e,f);
    G.ent[i].x=e.x; G.ent[i].y=e.y; G.ent[i].hp=e.hp; G.ent[i].maxhp=e.maxhp;
    G.ent[i].atk=e.atk; G.ent[i].arm=e.arm;
    G.ent[i].def=e.defidx>=0?&MONS[e.defidx]:NULL; }
  for(int i=0;i<G.nfloor;i++){ int v[3]; rd(v,sizeof(int)*3,f);
    G.floor[i].x=v[0]; G.floor[i].y=v[1]; G.floor[i].def=&ITEMS[v[2]]; }
  for(int i=0;i<26;i++){ int v; rd(&v,sizeof(int)*1,f);
    G.inv[i]=v>=0?&ITEMS[v]:NULL; }
  rd(&G.ntraps,sizeof(int),f);
  rd(G.traps,sizeof G.traps[0]*G.ntraps,f);
  fclose(f); G.over=0; say("Game loaded.","");
}

/* ---------- Economy: prices from scarcity, greed, environment ---------- */
static int base_price(const ItemDef *d){
  switch(d->kind){ case 'W': return d->power*15; case 'A': return d->power*20;
    case 'P': return 30; case 'F': return 5+d->power;
    case 'S': return 150; default: return 10; }
}
static int scarcity_pct(const ItemDef *d){ /* scrolls scarce; food scarcer deeper */
  if(d->kind=='S') return 300;
  if(d->kind=='F') return 100+G.depth*15;
  if(d->kind=='P') return 120;
  return 100;
}
static int price_of(const ItemDef *d){
  /* scarcity x greed x environment dominate; charisma is a nudge:
     +-1% per point from 10, capped +-10% (Case's design call) */
  int cha_pct=100-(G.cha-10); if(cha_pct<90)cha_pct=90; if(cha_pct>110)cha_pct=110;
  int p=base_price(d)*scarcity_pct(d)/100*G.greed_pct/100*cha_pct/100;
  return p<1?1:p;
}
static void stock_wares(Ent *trader){
  int shop=trader->def->glyph=='H';
  G.greed_pct=shop?70+((trader->x*31+trader->y*17)%41)      /* shops: 0.70x-1.10x, established */
                  :80+((trader->x*31+trader->y*17+G.depth*13)%81); /* wanderers: 0.80x-1.60x */
  G.nwares=0;
  for(int i=0;i<(shop?8:6);i++){
    const ItemDef *d; int guard=0;
    do{ d=&ITEMS[ri(NITEMS)]; }
    while((d->mindepth>G.depth+2||(d->kind=='S'&&ri(100)>=5)||
           strstr(d->name,"rat meat"))&&++guard<60);
    if(guard>=60) continue;
    G.wares[G.nwares]=d; G.ware_price[G.nwares]=price_of(d); G.nwares++;
  }
}

/* ---------- Terminal I/O ---------- */
#ifndef _WIN32
static struct termios orig;
static void raw(int on){
  if(on){ tcgetattr(0,&orig); struct termios t=orig;
    t.c_lflag&=~(ICANON|ECHO); tcsetattr(0,TCSANOW,&t); }
  else tcsetattr(0,TCSANOW,&orig);
}
static int getkey(void){ int c=getchar(); if(c==EOF) return 'q';
  if(c==27&&getchar()=='['){ c=getchar();
    return c=='A'?'k':c=='B'?'j':c=='C'?'l':c=='D'?'h':0; }
  return c; }
#else
static void raw(int on){ (void)on; }
static int getkey(void){ int c=_getch();
  if(c==0||c==224){ c=_getch();
    return c==72?'k':c==80?'j':c==77?'l':c==75?'h':0; }
  return c; }
#endif
static void draw(void){
  printf("\033[H");
  for(int y=0;y<H;y++){
    for(int x=0;x<W;x++){
      char c=' '; const char *col="";
      if(G.seen[y][x]){
        c=TILES[G.map[y][x]].glyph;
        if(G.map[y][x]==T_CORR) c='#';
        col=G.vis[y][x]?"":"\033[2m";
        if(G.vis[y][x]) for(int i=0;i<G.nfloor;i++)
          if(G.floor[i].x==x&&G.floor[i].y==y){ c=G.floor[i].def->glyph; col="\033[36m"; }
        if(G.vis[y][x]) for(int i=0;i<G.ntraps;i++)
          if(G.traps[i].known&&G.traps[i].x==x&&G.traps[i].y==y){ c='^'; col="\033[35m"; }
        Ent *e=G.vis[y][x]?ent_at(x,y):NULL;
        if(e){ c=e==PL?'@':e->def->glyph; col=e==PL?"\033[1;33m":"\033[31m"; }
      }
      printf("%s%c\033[0m",col,c);
    }
    printf("\r\n");
  }
  printf("HP %d/%d  Lv %d  XP %d/%d  Gold %d  Depth %d  Turn %d  %s\033[K\r\n",PL->hp,PL->maxhp,G.level,G.xp,G.level*20,G.gold,G.depth,G.turn,G.msg);
  fflush(stdout);
}

static void show_inv(void){
  printf("\033[H\033[2JInventory (letter = wield/wear/quaff/eat, d+letter = drop, any other key = close)\r\n\r\n");
  int any=0;
  for(int i=0;i<26;i++) if(G.inv[i]){ any=1;
    printf(" %c - %s%s%s\r\n",'a'+i,G.inv[i]->name,
      G.wielded==i?" (wielded)":"",G.worn==i?" (worn)":""); }
  if(!any) printf(" (empty)\r\n");
  fflush(stdout);
}

static void trade(void){
  Ent *t=&G.ent[G.trader_idx];
  if(G.nwares==0) stock_wares(t);
  for(;;){
    printf("\033[H\033[2J%s (greed x%.2f)   Your gold: %d\r\n\r\n",
      t->def->name,G.greed_pct/100.0,G.gold);
    for(int i=0;i<G.nwares;i++)
      printf(" %c - %-28s %4d gold\r\n",'a'+i,G.wares[i]->name,G.ware_price[i]);
    printf("\r\n letter=buy  s+letter=sell from pack (40%%)  q=leave\r\n");
    int any=0;
    for(int i=0;i<26;i++) if(G.inv[i]){ if(!any++){printf(" Pack:\r\n");any=1;}
      printf("  %c - %-28s sells %d\r\n",'a'+i,G.inv[i]->name,price_of(G.inv[i])*2/5); }
    fflush(stdout);
    int k=getkey();
    if(k=='q'||k==27) break;
    if(k=='s'){ int k2=getkey();
      if(k2>='a'&&k2<='z'&&G.inv[k2-'a']){
        int v=price_of(G.inv[k2-'a'])*2/5; G.gold+=v;
        snprintf(G.msg,sizeof G.msg,"Sold %s for %d gold.",G.inv[k2-'a']->name,v);
        if(G.wielded==k2-'a'){G.wielded=-1;PL->atk=4;}
        if(G.worn==k2-'a'){G.worn=-1;PL->arm=1;}
        G.inv[k2-'a']=NULL; }
      continue; }
    if(k>='a'&&k<'a'+G.nwares){ int i=k-'a', slot=inv_free();
      if(slot<0) say("Your pack is full.","");
      else if(G.gold<G.ware_price[i]) say("You cannot afford that.","");
      else{ G.gold-=G.ware_price[i]; G.inv[slot]=G.wares[i];
        snprintf(G.msg,sizeof G.msg,"Bought %s for %d gold (%c).",
          G.wares[i]->name,G.ware_price[i],'a'+slot);
        G.wares[i]=G.wares[--G.nwares]; G.ware_price[i]=G.ware_price[G.nwares]; } }
  }
  printf("\033[2J");
}

/* ---------- Main loop ---------- */
int main(int argc,char **argv){
  rng_state=argc>1?(uint32_t)strtoul(argv[1],0,10):(uint32_t)time(0);
  if(!rng_state) rng_state=1;
  memset(&G,0,sizeof G);
  PL->hp=PL->maxhp=16; PL->atk=4; PL->arm=1; PL->def=NULL; G.wielded=G.worn=-1; G.level=1; G.xp=0; G.gold=20; G.cha=10; G.trader_idx=-1;
  gen(1); say("Welcome to Delvelet. Find the stairs (>).","");
  raw(1); printf("\033[2J\033[?25l");
  while(!G.over){
    fov(); draw();
    int c=getkey(), dx=0, dy=0, acted=0;
    switch(c){
      case 'q': G.over=2; break;
      case 'h': dx=-1; break; case 'l': dx=1; break;
      case 'k': dy=-1; break; case 'j': dy=1; break;
      case 'y': dx=dy=-1; break; case 'u': dx=1;dy=-1; break;
      case 'b': dx=-1;dy=1; break; case 'n': dx=dy=1; break;
      case '4': dx=-1; break; case '6': dx=1; break;
      case '8': dy=-1; break; case '2': dy=1; break;
      case '7': dx=dy=-1; break; case '9': dx=1;dy=-1; break;
      case '1': dx=-1;dy=1; break; case '3': dx=dy=1; break;
      case '.': case '5': acted=1; break;
      case 'S': save_game(); break;
      case 'L': load_game(); printf("\033[2J"); break;
      case 'g': pickup(); acted=1; break;
      case 's': search(); acted=1; break;
      case 'i': { show_inv(); int k=getkey();
        if(k=='d'){ int k2=getkey(); if(k2>='a'&&k2<='z') drop_item(k2-'a'); }
        else if(k>='a'&&k<='z') apply_item(k-'a');
        printf("\033[2J"); acted=1; } break;
      case '>':
        if(G.map[PL->y][PL->x]==T_STAIRS){ gen(G.depth+1);
          say("You descend deeper...",""); acted=1; }
        else say("No stairs here.","");
        break;
    }
    if(G.over) break;
    if(dx||dy){ int r=move_or_attack(PL,dx,dy);
      if(r==2){ trade(); acted=1; } else if(r){ acted=1; check_trap(); } }
    if(!acted) continue;
    G.turn++;
    if(G.turn%10==0&&PL->hp<PL->maxhp) PL->hp++;
    for(int i=1;i<G.nent&&!G.over;i++) if(G.ent[i].hp>0) ai(&G.ent[i]);
  }
  printf("\033[?25h"); raw(0);
  printf("\n%s Depth %d, %d turns.\n",G.over==1?"You died.":"You quit.",G.depth,G.turn);
  return 0;
}
