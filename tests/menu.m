// Draw the bar by itself offscreen with AppKit and check bindings without an emulator.
#import "study_bar.m"
int main(void){
 @autoreleasepool {
 [NSApplication sharedApplication];
 if(!SDL_Init(SDL_INIT_EVENTS)) return 3;
 StudyRail *bar = [[StudyRail alloc]initWithFrame:NSMakeRect(0,0,56,640)];
 if(bar.items.count!=10) return 4;
 rail=bar;
 if (study_extra()!=155 || bar.items[1].tag!=SDLK_L || ![bar.items[1].title isEqualToString:@"字号"])return 9;
 storedScale=@"1.25";[bar refresh];
 NSMenu *menu=[bar sizeMenu];int checks=0,items=0;
 for(NSMenuItem *item in menu.itemArray)if(item.representedObject){
     items++; if(item.state==NSControlStateValueOn){
         checks++;double v=[item.representedObject doubleValue];if(v!=1.25&&v!=155)return 12;
     }
     if(item.target!=bar || (item.action!=@selector(pickScale:) && item.action!=@selector(pickReading:)))return 13;
     if(item.action==@selector(pickReading:)){
        [bar pickReading:item];SDL_Event msg;
        if(SDL_PeepEvents(&msg,1,SDL_GETEVENT,STUDY_ACTION,STUDY_ACTION)!=1 || msg.user.code!=-[item.representedObject intValue])return 16;
     }
 }
 if(items!=13||checks!=2)return 14;
 study_set_extra(0);if(study_extra()!=100)return 17;
 study_set_extra(0);if(study_extra()!=155)return 18;
 study_set_extra(-1);if(study_extra()!=175 || storedScale.doubleValue!=1.25)return 19;
 printf("Font menu %d options, %d checked and correct.\n",items,checks);
 for (int j=0;j<4;j++){
   [bar setFrameSize:NSMakeSize(56,j==0?640:j==1?784:j==2?288:476)];
   bar.portrait=j==1;
   [bar refresh];
   [bar setNeedsLayout:YES]; [bar layoutSubtreeIfNeeded];
   if(![bar.items[0].accessibilityLabel isEqualToString:j==1?@"横屏":@"竖屏"])return 5;
   NSRect prev=NSZeroRect;
   for(NSButton *b in bar.items) {
     if(!b.image || NSIsEmptyRect(b.frame) || !NSContainsRect(bar.bounds,b.frame)||NSIntersectsRect(prev,b.frame))return 6;
     prev=b.frame;
     [bar sendKey:b];
     SDL_Event msg;
     if(SDL_PeepEvents(&msg,1,SDL_GETEVENT,STUDY_ACTION,STUDY_ACTION)!=1 || msg.user.code!=b.tag)return 7;
     if (!j) printf("%s %d\n",b.title.UTF8String,msg.user.code);
   }
   printf("layout %d check pass\n",j);
 }
 SDL_Quit();
 }
 return 0;
}
