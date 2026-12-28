// SPDX-License-Identifier: MIT
#ifndef RV_SPONSOR_SWIPE_H
#define RV_SPONSOR_SWIPE_H
#include <math.h>

// A short flick and a deliberate drag are both valid. Do not let a
// mostly vertical drag or a reversed flick dismiss the current prompt.
static inline int RVSPRightward(double x,double y) {
    return isfinite(x) && isfinite(y) && x>1.25*fabs(y);
}
static inline int RVSPCommitSwipe(double x,double y,double vx,double width) {
    if (!RVSPRightward(x,y) || !isfinite(vx) || vx < -200 || !isfinite(width) || width<=0) return 0;
    return x>=fmin(64,fmax(28,width*.35)) || (x>=12 && vx>=500);
}
#endif
