// SPDX-License-Identifier: MIT
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <assert.h>
#include <math.h>
#include "../native/RVSpeedPresetRow.inc"

int main(void) {
    @autoreleasepool {
        assert(RVSpeedPresetRate(@"1.25")==125);
        assert(RVSpeedPresetRate(@"1,5")==150);
        assert(RVSpeedPresetRate(@"2.0")==200);
        assert(RVSpeedPresetRate(@"3.0")==300);
        assert(RVSpeedPresetRate(@"\uFFFC 3.0")==300);
        assert(RVSpeedPresetRate(@"3,00×")==300);
        assert(!RVSpeedPresetRate(@"3.05"));
        assert(!RVSpeedPresetRate(@"3 videos"));
        assert(!RVSpeedPresetRate(@"30"));
        assert(!RVSpeedPresetRate(nil));
        // Observed label centers on the 440pt sheet. The P badge
        // shifts the text right of the intended touch target.
        RVSpeedLabel row[]={
            {125,{{123,861},{26,14}}}, {150,{{208,861},{20,14}}},
            {200,{{290,861},{20,14}}}, {300,{{382,861},{20,14}}},
            {150,{{200,770},{40,20}}}
        };
        CGRect frame=RVSpeedPresetFrame(row,5,3);
        assert(CGRectContainsPoint(frame,CGPointMake(392,868)));
        assert(CGRectContainsPoint(frame,CGPointMake(372,868)));
        assert(!CGRectContainsPoint(frame,CGPointMake(300,868)));
        assert(!CGRectContainsPoint(frame,CGPointMake(372,812)));
        assert(CGRectIsEmpty(RVSpeedPresetFrame(row,5,2)));
        assert(CGRectIsEmpty(RVSpeedPresetFrame(row+1,4,2)));
        row[4].rect.origin.y=861;
        assert(CGRectIsEmpty(RVSpeedPresetFrame(row,5,3)));
        row[0].rect.origin.y-=20;
        assert(CGRectIsEmpty(RVSpeedPresetFrame(row,4,3)));
        row[0].rect.origin.y+=20;
        row[3].rect.origin.x+=40;
        assert(CGRectIsEmpty(RVSpeedPresetFrame(row,4,3)));
        row[3].rect.origin.x-=40;
        for (int i=0;i<4;i++) row[i].rect.origin.x=440-CGRectGetMaxX(row[i].rect);
        assert(CGRectContainsPoint(RVSpeedPresetFrame(row,4,3),CGPointMake(48,868)));
        assert(RVSpeedThreeXConfirmed(3.f));
        assert(!RVSpeedThreeXConfirmed(2.f));
        assert(!RVSpeedThreeXConfirmed(NAN));
        assert(!RVSpeedThreeXConfirmed(2.95f));
        puts("speed preset checks passed");
    }
    return 0;
}
