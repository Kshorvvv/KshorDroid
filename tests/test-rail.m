#import <study_bar.m>
int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSRect work=NSScreen.mainScreen.visibleFrame;
        NSWindow *win=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,1361,807)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
            backing:NSBackingStoreBuffered defer:NO];
        printf("visible %.0fx%.0f title %.0f\n",work.size.width,work.size.height,NSHeight(win.frame)-NSHeight(win.contentView.bounds));
        rail=[[StudyRail alloc]initWithFrame:NSMakeRect(1305,0,56,807)];
        [win.contentView addSubview:rail];
        int sizes[]={44,45,56,70,72,112};
        for(int k=0;k<6;k++){
            study_rail_place(sizes[k]);
            [rail layoutSubtreeIfNeeded];
            if(NSWidth(rail.frame)!=sizes[k]||NSMaxX(rail.frame)!=NSWidth(win.contentView.bounds))return 2;
            for(NSButton *b in rail.items) {
                if(!NSContainsRect(rail.bounds,b.frame)||fabs(NSMidX(b.frame)-NSMidX(rail.bounds))>.6)return 3;
            }
        }
        printf("All rail widths, position and button bounds OK\n");
        study_detach();
    }
    return 0;
}
