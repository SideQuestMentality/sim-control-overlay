// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#include "../bridge.hpp"
#include <obs.h>
#include <cstdio>
#include <initializer_list>
int main(int argc,char** argv) {
 for(int a=0;a<=100;a++)for(int b=0;b<=100;b++){
   const auto p=hud::miniOffset(a*.01f,b*.01f);
   float distance=std::hypot(float(a-50),float(b-50));
   if(std::abs(std::hypot(p.x,p.y)-31*std::min(distance/50,1.f))>.0001f)return 11;
   if(std::abs(p.x*(50-b)-p.y*(a-50))>.005f)return 12;
   if(p.x*(a-50)<0 || p.y*(50-b)<0)return 13;
 }
 printf("clamp passed\n");
 hud::Publisher pub;
 hud::Snapshot frame{};
 if(argc!=3)return 17;
 if(!obs_startup("en-US",nullptr,nullptr)) return 1;
 obs_video_info v{};
 v.graphics_module=argv[2];
 v.base_width=v.output_width=1280;
 v.base_height=v.output_height=720;
 v.fps_num=60; v.fps_den=1;
 v.output_format=VIDEO_FORMAT_RGBA;
 v.colorspace=VIDEO_CS_709;
 v.range=VIDEO_RANGE_FULL;
 if(obs_reset_video(&v)!=OBS_VIDEO_SUCCESS) return 2;
 obs_module_t* mod=nullptr;
 if(obs_open_module(&mod,argv[1],".")!=MODULE_SUCCESS || !obs_init_module(mod)) return 3;
 bool passed=true;
 for(int mode=0;mode<3;mode++) {
  auto s=obs_data_create();
  obs_data_set_int(s,"view",mode);
  auto src=obs_source_create_private("control_visualizer_hud","probe",s);
  if(!src)return 4;
  obs_data_release(s);
  obs_source_inc_active(src);
  for(int count=0;count<=33;count++){
   // Left only, right only, neither, then both disconnected. Reuse the
   // same source to catch stale pixels as panels disappear and reappear.
   const int hidden=count==30?2:count==31?1:count==32?3:0;
   for(int i=0;i<2;i++){
     auto& state=frame.sticks[i];
     state.model=count>16 ? count-16 : 0;
     state.simulation=state.model!=0;
     state.theme=hud::Orbital;
     state.appearance=hud::defaults(i,hud::Orbital);
     state.connected=1; state.mask=hud::All | ((count+i)%2 ? hud::Expanded : 0);
     state.count=3; state.buttons={1,2,3};
     wcscpy_s(state.actions[0].data(),17,L"Primary Fire");
     wcscpy_s(state.actions[1].data(),17,L"Secondary Fire");
     wcscpy_s(state.actions[2].data(),17,L"Countermeasures");
     state.axes={.5f+(i?-1:1)*count/32.f,.5f+(i?1:-1)*(16-count)/32.f,.5f,0,1,1};
   }
   if(count>16) for(auto& state:frame.sticks) state.axes={0,1,.4f,.5f,.6f,.8f};
   if(count>=22) for(int hand=0;hand<2;++hand) {
     auto& state=frame.sticks[hand];
     state.model=hud::firstPedal+(count-22)%4;
     state.theme=hud::Theme((count-22+hand)%4);
     state.options.transparency=count<26?100:40;
     state.options.showName=count>=26;
     if(state.options.showName) wcscpy_s(state.name.data(),state.name.size(),hud::powerViews[state.model].name);
     state.axes={hand?1.f:0.f,hand?0.f:1.f,hand?1.f:0.f,-1,-1,-1};
     state.count=0;
   }
   if(count>=30) for(int i=0;i<2;i++) {
       auto& state=frame.sticks[i];
       state={};
       state.appearance=hud::defaults(i);
       state.connected=count!=33;
       state.mask=(hidden&(1<<i))?hud::UnassignedPanel:hud::All;
       state.axes.fill(.5f);
   }
   if(!pub.publish(frame))return 15;
   Sleep(100);
  obs_enter_graphics();
  for(float scale:{1.f,.51f,1.37f}){
   int w=int(obs_source_get_width(src)*scale),h=int(obs_source_get_height(src)*scale);
   if(obs_source_get_width(src)!=(mode?486u:960u) || obs_source_get_height(src)!=420)return 5;
   auto rt=gs_texrender_create(GS_BGRA,GS_ZS_NONE);
   auto st=gs_stagesurface_create(w,h,GS_BGRA);
   if(!gs_texrender_begin(rt,w,h))return 6;
   vec4 clear{};
   gs_clear(GS_CLEAR_COLOR,&clear,0,0);
   gs_ortho(0,float(obs_source_get_width(src)),0,float(obs_source_get_height(src)),-100,100);
   obs_source_video_render(src);
   gs_texrender_end(rt);
   gs_stage_texture(st,gs_texrender_get_texture(rt));
   unsigned char* data; unsigned stride;
   if(!gs_stagesurface_map(st,&data,&stride))return 7;
   int transparent=0,partial=0,solid=0,pink=0,teal=0,orange=0;
   int visible[2]{};
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    auto p=data+y*stride+x*4;
    if(p[3])++visible[mode?mode-1:int(x>=w/2)];
    if(!p[3])transparent++;else if(p[3]<255)partial++;else solid++;
    if((p[0]-p[1])*255 > 24*p[3]+3*255 && p[2]>p[1]+10){if(pink==0)printf("FLAG %d,%d RGBA %d,%d,%d,%d\n",x,y,p[2],p[1],p[0],p[3]);pink++;}
    if(p[1]>p[2]+50&&p[0]>p[2]+40)teal++;
    if(p[2]>p[0]+50&&p[1]>p[0]+30)orange++;
   }
   if(count>=30) {
       for(int hand=0;hand<2;hand++){
           if(mode && mode!=hand+1)continue;
           const bool blank=(hidden&(1<<hand))!=0;
           if(blank ? visible[hand]!=0 : visible[hand]<100){
               printf("FAIL visibility mode=%d count=%d hand=%d pixels=%d\n",mode,count,hand,visible[hand]);
               passed=false;
           }
       }
   } else if(scale==1.f){
    for(int hand=0;hand<2;hand++){
     if(mode && mode!=hand+1)continue;
     int dx=mode?0:474*hand;
     bool expanded=(count+hand)%2;
     // Top stroke of first action, away from twist, and end of the last chip.
     auto lit=[&](int u,int py) {
       auto p=data+py*stride+(dx+u)*4;
       return (hand?p[2]:p[1])>130;
     };
     if(count>=22) {
         auto& state=frame.sticks[hand];
         auto alpha=[&](int u,int py){return data[py*stride+(dx+u)*4+3];};
         const int expected=count<26?0:153;
         if(abs(int(alpha(50,90))-expected)>2) {
             printf("FAIL background %d alpha %d expected %d\n",count,alpha(50,90),expected);passed=false;
         }
         const bool brakes=state.model!=15;
         if(!lit(hand?417:69,brakes?363:251)) {printf("FAIL rudder %d\n",count);passed=false;}
         if(brakes && (!lit(hand?343:143,120) || lit(hand?143:343,120))) {
             printf("FAIL brakes %d hand %d\n",count,hand);passed=false;
         }
         if(state.options.showName) {
             int glyphs=0;
             for(int y=43;y<59;++y)for(int x=55;x<335;++x) if(alpha(x,y)>200) ++glyphs;
             if(glyphs<60){printf("FAIL device label %d\n",count);passed=false;}
         }
         continue;
     }
     if(count>16) {
         auto& def=hud::powerViews[count-16];
         float pitch=(def.axes>def.levers?247.f:418.f)/def.levers;
         for(unsigned n=0;n<def.levers;++n) {
             int cx=int(34+pitch*(n+.5f));
             float end=16+(expanded?322.f:356.f)-60;
             int yy=int(end-(end-114)*frame.sticks[hand].axes[n]);
             if(!lit(cx,yy+4)){printf("FAIL lever %u view %d mode %d hand %d\n",n,count-16,mode,hand);passed=false;}
         }
         continue;
     }
     if(lit(175,324)!=expanded || !lit(expanded?244:175,358)) {
         printf("FAIL rows hand=%d mode=%d count=%d\n",hand,mode,count);passed=false;
     }
     if(expanded)continue;
     for(int bank=0;bank<2;bank++)for(int z=0;z<16;z++){
      float angle=(7.5f-z)*.116f;
      int u=int(dx+168+(bank?143:-143)*cosf(angle)),sampleY=int(197+143*sinf(angle));
      auto pixel=data+sampleY*stride+u*4;
      bool active=hand?pixel[2]>180:pixel[1]>180;
      if(active!=(z<(bank?16-count:count))){ printf("FAIL %d %d %d %d\n",hand,bank,count,z);passed=false; }
     }
     auto mini=data+226*stride+(dx+398)*4;
     if((hand?mini[2]:mini[1])<180)return 16;
    }
   }
   printf("CHECK %d %dx%d transparent %d partial %d solid %d pink %d teal %d amber %d\n",mode,w,h,transparent,partial,solid,pink,teal,orange);
   if(count<30)passed &= transparent>0 && partial>0 && solid>0 && !pink;
   gs_stagesurface_unmap(st);gs_stagesurface_destroy(st);gs_texrender_destroy(rt);
  }
  obs_leave_graphics();
  }
  obs_source_dec_active(src);
  obs_source_release(src);
 }
 obs_shutdown();
 return passed?0:8;
}








