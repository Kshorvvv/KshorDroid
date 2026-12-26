// Window dimensions in AppKit points. A fixed window aspect ratio also
// scales the space reserved for the rail. Assign the actual remainder to it.
#ifndef STUDY_GEOMETRY_H
#define STUDY_GEOMETRY_H
#define STUDY_RAIL 56
static inline int study_rail_width(int ww,int wh,int fw,int fh) {
    if(fh<=0 || fw<=fh || wh<=0 || ww<=0)return STUDY_RAIL;
    int available=ww-(int)(((long long)wh*fw+fh/2)/fh);
    return available<44?44:(available>112?112:available);
}
#endif
