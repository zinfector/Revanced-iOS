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
        puts("Comment preview matching checks passed");
    }
    return 0;
}
