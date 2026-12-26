#include <study_guard.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
static void exercise(int w,int h,int x0,int y0,int x1,int y1) {
 struct guard_state guard={0};
 const int n=w*h;
 uint8_t *frame=malloc(n*3/2);
 int stride[3]={w,w/2,w/2};
 uint8_t *planes[3]={frame,frame+n,frame+5*n/4};
 memset(frame,207,n);
 memset(frame+n,128,n/2);
 for (int i=0;i<30;i++){
   assert(!guard_frame(&guard,frame,w,w,h,i*42));
   assert(!guard.last_action);
 }
 for(int y=y0-6;y<y1+6;y++) memset(frame+w*y+x0-7,235,x1-x0+14);
 for(int y=y0;y<y1;y++)memset(frame+w*y+x0,16,x1-x0);
 assert(!guard_frame(&guard,frame,w,w,h,1500));
 assert(guard.last_action!=0); if(w<h)assert(abs(guard.top-y0)<14);
 guard_replace(&guard,planes,stride,w,h);
 assert(frame[w*((y0+y1)/2)+w/2]==207);
 for(int i=0;i<20;i++){
   for(int y=y0-6;y<y1+6;y++) memset(frame+w*y+x0-7,235,x1-x0+14);
   for(int y=y0;y<y1;y++) memset(frame+w*y+x0,55+((y+i)%31),x1-x0);
   assert(!guard_frame(&guard,frame,w,w,h,1700+42*i));assert(!guard.last_action);
 }
 for(int y=y0;y<y1;y++)memset(frame+w*y+x0,16,x1-x0);
 int held=guard_frame(&guard,frame,w,w,h,2540);printf("size=%d,%d x=%d y=%d held=%d box=%d %d %d %d loc=%d run=%d last=%llu\n",w,h,x0,y0,held,guard.left,guard.top,guard.right,guard.bottom,guard.located,guard.run,guard.last_good);assert(held);assert(guard_frame(&guard,frame,w,w,h,2582));
 assert(!guard_frame(&guard,frame,w,w,h,3000));assert(!guard.last_action);
 memset(frame,16,n);
 assert(!guard_frame(&guard,frame,w,w,h,3042));assert(!guard.last_action);
 free(frame);
 printf("%dx%d passed. Normal activity, first black frame, short and persistent loss, dark screen.\n",w,h);
}
int main(void){setbuf(stdout,NULL);exercise(800,1280,145,228,656,523);exercise(800,1280,145,256,656,551);exercise(1280,800,500,172,780,332);exercise(1792,1120,702,215,1090,438);exercise(1792,1120,747,215,1045,438);exercise(1792,1120,702,235,1090,458);exercise(1120,1792,203,320,918,731);exercise(1120,1792,284,354,836,768);}
