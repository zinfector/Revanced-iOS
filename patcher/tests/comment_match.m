// SPDX-License-Identifier: MIT
#import <Foundation/Foundation.h>
#include <assert.h>
#include <stdio.h>
#import "../native/RVCommentMatch.inc"

int main(void) {
    @autoreleasepool {
        NSIndexPath *first=[NSIndexPath indexPathWithIndex:0],*second=[NSIndexPath indexPathWithIndex:1];
        NSString *preview=RVCommentText(@"  A long\n example about the city… ");
        NSString *body=RVCommentText(@"A long example about the city and its history");
        BOOL duplicate=NO;
        NSDictionary *rows=@{first:@[@"Pinned message"],second:@[body,body]};
        assert([RVCommentUniqueRow(preview,rows,&duplicate) isEqual:second] && !duplicate);
        assert(!RVCommentUniqueRow(@"Missing entry",rows,&duplicate) && !duplicate);
        assert(!RVCommentSameText(@"Thanks!",@"Thanks!"));
        assert(!RVCommentSameText(@"A long example",body));
        assert(RVCommentSameText(@"A long example",@"A long example"));
        assert(RVCommentSameText(RVCommentText(@"This is a long enough string..."),@"This is a long enough string for a test"));
        assert(!RVCommentSameText(@"A long example about the city",@"Another long example about the city"));
        rows=@{first:@[preview],second:@[body]};
        assert(!RVCommentUniqueRow(preview,rows,&duplicate) && duplicate);
        assert(!RVCommentUniqueRow(nil,rows,&duplicate));
        assert(!RVCommentText(nil));
        assert(RVCommentSameText(body,RVCommentText(@"A long example about the city... Read more")));
        assert(RVCommentSameText(body,RVCommentText(@"A long example about the city…")));
        assert(RVCommentSameText(@"An example",RVCommentText(@"\u200eAn ex\u200bample\u200f")));
        assert(!RVCommentSameText(body,@"A long example"));
        assert(!RVCommentSameText(body,@"A long example about the countryside"));
        assert(RVCommentOffset(300,920,505,-10,2000)==715);
        assert(RVCommentOffset(300,100,505,-10,2000)==-10);
        assert(RVCommentOffset(300,920,505,-10,400)==400);
        assert(RVCommentOffset(0,120,505,-10,-12)==-10);
        // Overlay header, pre-inset collection and absent header respectively.
        assert(RVCommentTop(310,424,424,YES)==424);
        assert(RVCommentTop(424,424,538,YES)==424);
        assert(RVCommentTop(424,377,424,YES)==424);
        assert(RVCommentTop(310,0,377,NO)==377);
        // A readable row can still sit too low. Align its author and
        // avatar, then follow the collapsing header on the next pass.
        assert(!RVCommentAtTop(505,424));
        assert(RVCommentOffset(300,505,424,0,900)==381);
        assert(RVCommentOffset(381,424,377,0,900)==428);
        assert(RVCommentAtTop(377.5,377));
        assert(!RVCommentAtTop(375,377));
        assert(RVCommentOffset(428,377,377,0,900)==428);
        assert(RVCommentOffset(890,505,377,0,900)==900);
        assert(!RVCommentReadable(872,54,420,860));
        assert(!RVCommentReadable(419,70,425,860));
        assert(!RVCommentReadable(844,100,425,860));
        assert(RVCommentReadable(505,800,425,860));
        assert(RVCommentReadable(840,18,425,860));
        puts("Comment preview matching checks passed");
    }
    return 0;
}
