#include "sprites.h"
#include "tilemap.h"
#include "lib_archive.h"
#include <cmath>
#include <cstdio>
#include <set>
int fails=0;
void check(bool ok, const char* what){ if(!ok){ printf("NG %s\n", what); fails++; } else printf("ok %s\n", what); }
int main(){
  const std::string D="/mnt/user-data/uploads/SHADOWCD";
  std::string err;

  std::vector<MapObject> objs; SpriteSet sp;
  check(loadLevelSprites(D,"ruinsa",objs,sp,&err), "load ruinsa objects");
  check(objs.size()==69, "ruinsa has 69 objects");
  struct Exp{ uint32_t pic; double x,y; const char* name; };

  Exp e[5] = { {1133, 2, 52, "tripod2"}, {1027, 64+29, 22*64+29, "tree1"}, {1038, 64+32, 25*64+32, "treeflower1"},
               {962, 64+32, 26*64+32, "bones"}, {1027, 2*64+32, 11*64+32, "tree1"} };
  for(int i=0;i<5;i++){
    char buf[128];
    snprintf(buf,128,"object %d (%s): picture %u", i, e[i].name, e[i].pic);
    check(objs[i].pic==e[i].pic, buf);
    snprintf(buf,128,"object %d (%s): position", i, e[i].name);
    check(std::fabs(objs[i].x-e[i].x)<1e-9 && std::fabs(objs[i].y-e[i].y)<1e-9, buf);
  }

  int badPic=0, nullPic=0;
  for(const auto& o: objs){
    auto* p = sp.get(o.pic);
    if(!p){ nullPic++; continue; }
    int cols = (*p)[2] | ((*p)[3]<<8);
    if(cols<=0 || 4+2*cols > (int)p->size()) badPic++;
  }
  check(nullPic==0, "all object pictures are loaded");
  check(badPic==0, "all picture column tables fit inside the picture");

  SpriteSet all; int levels=0, errs=0;
  LibArchive lib; lib.open(D+"/SHADOW.LIB",&err);
  for(const auto& en: lib.entries()){
    std::string n=en.name; if(n.size()<5||n.substr(n.size()-4)!=".ojt") continue;
    std::vector<MapObject> o; SpriteSet s; levels++;
    if(!loadLevelSprites(D,n.substr(0,n.size()-4),o,s,&err)){ errs++; continue; }
    for(const auto& ob: o){ auto* p=s.get(ob.pic); if(!p){errs++; continue;} int c=(*p)[2]|((*p)[3]<<8); if(c<=0||4+2*c>(int)p->size()) errs++; }
  }
  printf("levels with objects=%d, problems=%d\n", levels, errs);

  std::vector<MapObject> wo; SpriteSet ws; loadLevelSprites(D,"wateraci",wo,ws,&err);
  bool has1753=false; for(auto& ob: wo) if(ob.pic==1753) has1753=true;
  check(has1753, "wateraci: picture 1753 (CD item 876) is a column picture and is placed");
  check(errs==0, "all levels: placed objects are consistent");
  printf("fails=%d\n", fails); return fails;
}
