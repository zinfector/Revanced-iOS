// SPDX-License-Identifier: MIT
#ifndef RV_HOME_GEOMETRY_H
#define RV_HOME_GEOMETRY_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>

// All dimensions are in points. Only positively identified video cards
// may share a row. Unknown content is always HCFull.
typedef enum { HCFull, HCVideo, HCSpacer, HCPlaceholder } HCRole;
typedef struct { HCRole role; double height; } HCItem;
typedef struct { double x,y,w,h; } HCFrame;

static inline double hcWidth(double width,int columns) {
    if (!isfinite(width) || width<=0 || columns<1 || columns>3) return 0;
    if (columns==1) return width;
    // One 8pt gutter on each side and between neighboring cards.
    double usable=width-8*(columns+1);
    return usable>0 ? usable/columns : 0;
}
static inline int hcMaxColumns(double width,double minimum) {
    if (!isfinite(minimum) || minimum<=0) return 1;
    return hcWidth(width,3)>=minimum ? 3 : hcWidth(width,2)>=minimum ? 2 : 1;
}
// Phone portrait uses a compact title and avatar rail. Allow 3 tiles
// starting at 368pt, including the two margins and two inter-item gaps.
static inline int hcPhoneColumns(double width) { return hcMaxColumns(width,112); }
// Project the player's native (untransformed) frame around its parent's
// layer anchor. The same input always yields the same matrix.
typedef struct { double scale,dx,dy; } HCInlineFit;
// Inline mute and CC occupy a fixed 100 x 112 points. Leave room for
// those controls plus the bottom quarter reserved for scrubbing. Use
// player bounds before the watch's scale, never a transformed overlay.
static inline double hcInlineControlScale(int columns,double w,double h) {
    if (columns<2 || columns>3 || !isfinite(w+h) || w<1 || h<1) return 1;
    return fmin(1,fmin(w/288.,h/162.));
}
static inline int hcBoxNeedsFit(HCFrame a,HCFrame b) {
    if (!isfinite(a.x+a.y+a.w+a.h+b.x+b.y+b.w+b.h) || a.w<1 || a.h<1 || b.w<1 || b.h<1) return 0;
    return fabs(a.w-b.w)>.5 || fabs(a.h-b.h)>.5 || fabs(a.x-b.x)>.5 || fabs(a.y-b.y)>.5;
}
static inline int hcInlineFit(HCFrame src,HCFrame dst,double ax,double ay,HCInlineFit *out) {
    if (!out || !isfinite(src.x+src.y+src.w+src.h+dst.x+dst.y+dst.w+dst.h+ax+ay) ||
        src.w<1 || src.h<1 || dst.w<1 || dst.h<1) return 0;
    double ratio=fmin(dst.w/src.w,dst.h/src.h);
    if (ratio<.1 || ratio>5) return 0;
    if (fabs(src.w-dst.w)<.5 && fabs(src.h-dst.h)<.5) ratio=1;
    out->scale=ratio;
    out->dx=dst.x+dst.w*.5-ax-ratio*(src.x+src.w*.5-ax);
    out->dy=dst.y+dst.h*.5-ay-ratio*(src.y+src.h*.5-ay);
    if (fabs(out->dx)<.25) out->dx=0;
    if (fabs(out->dy)<.25) out->dy=0;
    return 1;
}
// 21.39.4's regular compact video rail is 112pt, typically 96pt
// at full width. Preserve larger bands such as supplemental actions.
static inline double hcProjectedHeight(double w,double h,double target,int columns) {
    if (fabs(w-target)<.5) return h;
    double rail=h-w*.5625;
    double base=columns==1 ? 96 : 112;
    // A one-line native title can carry a 44pt action below its 76pt
    // metadata. The action remains present below the taller compact rail.
    if (columns>1 && w>target && w>=368 && (fabs(rail-120)<.6 || fabs(rail-140)<.6)) rail=base+44;
    else if (w>target && rail<111) rail=base;
    else if (columns==1) rail=fmax(base,rail-16);
    else rail=fmax(base,rail);
    return round(rail)+(columns==1 ? ceil(target*.5625*3) : floor(target*.5625*3))/3;
}
// On 21.39.4 the native menu is centered 36 points from the trailing
// edge of both 136pt and 208pt tiles. Test its untransformed footprint.
static inline int hcMenuCandidate(double trailing,double centerY,double titleY,double w,double h) {
    return trailing>=17 && trailing<=43 && fabs(centerY-titleY-10)<=11 &&
        w>=14 && w<=56 && h>=10 && h<=56 && fabs(h-w)<=18;
}
typedef struct { HCFrame title,avatar,channel; double font,menuX,menuY; } HCMeta;
static inline int hcMetadata(double width,double titleY,double channelX,double channelY,
                             double lineHeight,int rtl,int hasMenu,HCMeta *out) {
    if (!out || !isfinite(width) || width<112 || !isfinite(titleY) ||
        !isfinite(channelX) || !isfinite(channelY) || !isfinite(lineHeight) ||
        lineHeight<=0 || channelX<26 || channelX>=width || channelY-titleY<13) return 0;
    double logo=width<160 ? 16 : 18;
    double titleWidth=width-6-(hasMenu ? 6 : 38);
    double start=titleY-(width<160 ? 3 : 1);
    double titleHeight=channelY-start-1;
    out->title=(HCFrame){rtl && !hasMenu ? 38 : 6,start,titleWidth,titleHeight};
    out->avatar=(HCFrame){rtl ? width-6-logo : 6,
        channelY+(fmin(14,lineHeight)-logo)/2,logo,logo};
    double trailing=hasMenu ? 30 : 6;
    out->channel=(HCFrame){rtl ? trailing : 10+logo,channelY,width-10-logo-trailing,lineHeight};
    out->menuX=rtl ? 15 : width-15;out->menuY=channelY+fmin(14,lineHeight)*.5;
    out->font=width<160 ? 12 : 14;
    return 1;
}
// Measure separation, not centroid motion. A parallel two-finger scroll
// must not start zooming. Keep this independent of the release threshold.
static inline int hcPinchStarts(double initial,double span) {
    return isfinite(initial) && isfinite(span) && initial>=10 && span>0 && fabs(span-initial)>=3;
}
// Signed progress from the change in two-finger distance. Give a close
// pinch enough travel for multiple visible frames, even at high velocity.
static inline double hcTravelDistance(double start,int inward) {
    double full=fmin(108,fmax(58,start*.36));
    return inward ? fmin(full,start*.72) : full;
}
static inline double hcTravel(double start,double span,int current,int maximum) {
    if (!isfinite(start) || !isfinite(span) || start<=0 || span<0 ||
        current<1 || current>maximum || (span<start && current==maximum) ||
        (span>start && current==1)) return 0;
    double full=hcTravelDistance(start,span<start);
    return fmax(-1,fmin(1,(span-start)/full));
}
// Keep the first quarter linear. Continue with the same slope at the
// join, leaving the exact endpoint to the release animation. The former
// full-travel distance now shows 62.5%, twice that distance shows 77.5%.
static inline double hcFeedback(double start,double span,int current,int maximum) {
    double travel=hcTravel(start,span,current,maximum);
    if (fabs(travel)<=.25) return travel;
    double distance=fabs(span-start)/hcTravelDistance(start,span<start);
    return copysign(1-.5625/(distance+.5),travel);
}
static inline double hcFollow(double previous,double goal,double dt) {
    // Bound large jumps by elapsed time on variable-refresh displays.
    double delta=goal-previous;
    if (fabs(delta)<.0008) return goal;
    dt=fmin(1./30,fmax(0,dt));
    double limit=fmin(.14,dt/.125);
    // Small movements and reversals should respond on the touch itself.
    if (fabs(delta)<=limit) return goal;
    return previous+copysign(limit,delta);
}
// Do not skip the middle of a release if preparing cells took a frame.
static inline double hcSettleTime(double elapsed,double dt) {
    return elapsed+fmax(0,fmin(dt,1./40));
}
// Velocity is in grid steps per second. Only project a recent flick in
// the direction of travel, never a held pinch or a reversing movement.
static inline int hcRelease(int current,int maximum,double travel,double speed,double age) {
    if (current<1 || current>maximum || maximum>3 || !isfinite(travel)) return current;
    double amount=fabs(travel);
    if (amount<.12) return current;
    if (isfinite(speed) && age>=0 && age<=.09 && speed*travel>0 && fabs(speed)>=2.25)
        amount+=fmin(.39,.09*fabs(speed));
    if (amount<.5) return current;
    if (travel<0 && current<maximum) return current+1;
    if (travel>0 && current>1) return current-1;
    return current;
}
// Monotone cubic with the current presentation speed at release and
// zero terminal speed. Limit the tangent to prevent overshoot.
static inline double hcSettle(double start,double end,double velocity,double duration,double elapsed) {
    if (elapsed>=duration || start==end) return end;
    if (elapsed<=0) return start;
    double t=elapsed/duration,remaining=1-t;
    double tangent=fmin(3,fmax(0,velocity*duration/(end-start)));
    return start+(end-start)*(t*t*(3-2*t)+tangent*t*remaining*remaining);
}
static inline double hcPreviewScale(double progress) {
    return 1+progress*(progress<0 ? (1-.82) : (1.22-1));
}
static inline double hcPinchFraction(double scale,int current,int maximum) {
    if (!isfinite(scale) || scale<=0 || current<1 || current>maximum ||
        (scale<1 && current==maximum) || (scale>1 && current==1)) return 0;
    // Internal scale conversion shared by finger tracking and settling.
    return fmin(1,scale<1 ? (1-scale)/(1-.82) : (scale-1)/(1.22-1));
}
static inline HCFrame hcTween(HCFrame a,HCFrame b,double p) {
    if (p<=0) return a;
    if (p>=1) return b;
    return (HCFrame){a.x+(b.x-a.x)*p,a.y+(b.y-a.y)*p,a.w+(b.w-a.w)*p,a.h+(b.h-a.h)*p};
}
// A badge travels with the closest corner, retaining its point dimensions
// and edge insets. Progress strips stretch horizontally only.
typedef enum { HCFree, HCCorner, HCProgress } HCOverlay;
static inline HCOverlay hcOverlayKind(double w,HCFrame r) {
    double h=w*9/16,right=w-r.x-r.w,bottom=h-r.y-r.h;
    if (!(w>=112 && r.x>=-1 && r.y>=-1 && right>=-1 && bottom>=-1)) return HCFree;
    if (r.h>0 && r.h<=5 && bottom<=6 && r.w>=w*.65) return HCProgress;
    if (r.w>=10 && r.w<=fmin(116,w*.79) && r.h>=9 && r.h<=40 &&
        fmin(r.x,right)<=22 && fmin(r.y,bottom)<=22) return HCCorner;
    return HCFree;
}
static inline HCFrame hcOverlayFrame(double w,double dest,HCFrame r,HCOverlay kind) {
    if (kind==HCFree) return r;
    if (kind==HCProgress) {r.x*=dest/w;r.w*=dest/w;}
    else if (r.x+r.w*.5>w*.5) r.x+=dest-w;
    if (r.y+r.h*.5>w*9/32) r.y+=(dest-w)*9/16;
    return r;
}
// Return a child transform in parent points, before uniform media scaling.
static inline HCFrame hcOverlayTransform(double w,double dest,HCFrame r,HCOverlay kind,double ax,double ay) {
    HCFrame t=hcOverlayFrame(w,dest,r,kind);
    double k=w/dest;
    return (HCFrame){(t.x+t.w*ax)*k-(r.x+r.w*ax),(t.y+t.h*ay)*k-(r.y+r.h*ay),
                     kind==HCProgress ? 1 : k,k};
}
// Transform around the layer center. Matching the top edge keeps the media
// directly above the separately typeset caption at every gesture fraction.
static inline double hcMediaTransform(HCFrame a,HCFrame f,double *dx,double *dy) {
    double ratio=f.w/a.w;
    *dx=f.x+f.w*.5-a.x-a.w*.5;
    *dy=f.y+a.h*ratio*.5-a.y-a.h*.5;
    return ratio;
}
static inline int hcSnap(int current,int maximum,double scale,int ended) {
    if (!ended || !isfinite(scale) || scale<=0 || current<1 || current>3 ||
        maximum<1 || maximum>3) return current;
    if (scale<=0.82 && current<maximum) return current+1;
    if (scale>=1.22 && current>1) return current-1;
    return current;
}

// Measure each item at its destination width before planning. The output
// is indexed in source order, never sorted by y. Discard it on failure.
// One column belongs to the original native layout.
static inline int hcPlan(const HCItem *items,size_t count,double width,int columns,
                         HCFrame *output,double *height) {
    const double card=hcWidth(width,columns);
    if (!items || !count || count>SIZE_MAX/sizeof(HCFrame) || !output || !height ||
        columns<2 || card<=0) return 0;
    for (size_t k=0;k<count;k++) {
        if ((unsigned)items[k].role>HCPlaceholder ||
            !isfinite(items[k].height) || items[k].height<=0) return 0;
    }
    double y=0;
    size_t i=0;
    while (i<count) {
        if (items[i].role!=HCVideo) {
            double h=items[i].role==HCPlaceholder ? 1 : items[i].height;
            if (!isfinite(y+h) || y+h<=y) return 0;
            output[i++]=(HCFrame){0,y,width,h};
            y+=h;
            continue;
        }
        // Spacers follow their preceding tile, so two 8pt strips consume
        // one band. Empty ad placeholders never take a column or end a row.
        const size_t first=i;
        int used=0;
        double x=0,bottom=y,tallest=y,rowEnd=y;
        while (i<count && items[i].role!=HCFull) {
            HCRole role=items[i].role;
            if (role==HCVideo) {
                if (used==columns) break;
                x=8+used*(card+8);
                if (used && x<8+(used-1)*(card+8)+card) return 0;
                if (!isfinite(x+card) || x+card>width) return 0;
                used++;
                bottom=y;
            }
            if (role!=HCPlaceholder) {
                double h=items[i].height;
                if (!isfinite(bottom+h) || bottom+h<=bottom) return 0;
                output[i]=(HCFrame){x,bottom,card,h};
                bottom+=h;
                if (role==HCVideo && bottom>tallest) tallest=bottom;
                if (bottom>rowEnd) rowEnd=bottom;
            }
            i++;
        }
        y=rowEnd;
        for (size_t k=first;k<i;k++) {
            if (items[k].role!=HCPlaceholder) continue;
            if (y+1<=y) return 0;
            output[k]=(HCFrame){0,y,width,1};
            y+=1;
        }
        if (i<count && y<tallest+8) y=tallest+8;
    }
    if (!isfinite(y)) return 0;
    *height=y;
    return 1;
}

// Focus is viewport-relative. Restore only the same entry in the same
// feed generation, after remeasurement and content-size publication.
static inline double hcOffset(HCFrame before,HCFrame after,double oldOffset,double focusY,
                              double minOffset,double maxOffset) {
    if (!isfinite(minOffset)) return isfinite(oldOffset) ? oldOffset : 0;
    if (!isfinite(maxOffset) || maxOffset<=minOffset) return minOffset;
    if (!isfinite(oldOffset)) return minOffset;
    double offset=oldOffset;
    if (isfinite(focusY) && isfinite(before.y) && isfinite(after.y) &&
        isfinite(before.h) && before.h>0 && isfinite(after.h) && after.h>0) {
        double fraction=(oldOffset+focusY-before.y)/before.h;
        double target=after.y+after.h*fmin(1,fmax(0,fraction))-focusY;
        if (isfinite(fraction) && isfinite(target)) offset=target;
    }
    return fmax(minOffset,fmin(maxOffset,offset));
}
#endif
