// SPDX-License-Identifier: MIT
// Sample only the existing layout on USB request. No reloads, text, IDs,
// content payloads, or requests to manufacture cells for offscreen entries.
static id RVHomeMetric(CGFloat value) {
    return isfinite(value) ? @(value) : (id)NSNull.null;
}
static NSDictionary *RVHomeLayoutReport(void) {
    if (!NSThread.isMainThread || !RVEnabled(@"diagnostics")) return @{};
    RVAdDisplayState *state=RVAdDisplayLastOwner;
    UIViewController *owner=state.owner;
    if (![owner isKindOfClass:NSClassFromString(@"YTAppCollectionViewController")] ||
        !owner.viewIfLoaded.window || objc_getAssociatedObject(owner,RVAdDisplayKey)!=state)
        return @{@"status":@"collection_not_foreground"};
    UICollectionView *view=RVObject(owner,"collectionView");
    if (![view isKindOfClass:UICollectionView.class] || !view.window)
        return @{@"status":@"collection_unavailable"};
    NSArray *sections=RVObject(owner,"sectionControllers");
    if (![sections isKindOfClass:NSArray.class]) sections=@[];
    NSArray *visible=view.indexPathsForVisibleItems;
    RVHomeState *grid=RVHomeGet(view);
    NSInteger count=view.numberOfSections;
    NSMutableArray *items=[NSMutableArray array];
    NSIndexPath *firstVisible=[visible sortedArrayUsingSelector:@selector(compare:)].firstObject;
    NSInteger first=firstVisible ? MAX(0,firstVisible.section-3) : 0;
    for (NSInteger s=first;s<count && s<first+40 && items.count<64;s++) {
        NSInteger total=[view numberOfItemsInSection:s];
        id controller=(NSUInteger)s<sections.count ? sections[s] : nil;
        for (NSInteger i=0;i<total && items.count<64;i++) {
            NSIndexPath *path=[NSIndexPath indexPathForItem:i inSection:s];
            UICollectionViewLayoutAttributes *attr=[view.collectionViewLayout layoutAttributesForItemAtIndexPath:path];
            NSMutableDictionary *row=[@{@"section":@(s),@"item":@(i),@"placeholder":@(RVAdPlaceholderAt(controller,i)),
                @"visible":@([visible containsObject:path]),@"has_layout":@(attr!=nil)} mutableCopy];
            if (attr) {
                row[@"left"]=RVHomeMetric(attr.frame.origin.x);
                row[@"grid_role"]=grid.measure.roles[path] ?: @0;
                row[@"top"]=RVHomeMetric(attr.frame.origin.y);
                row[@"height"]=RVHomeMetric(attr.frame.size.height);
                row[@"width"]=RVHomeMetric(attr.frame.size.width);
                row[@"hidden"]=@(attr.hidden);
            }
            [items addObject:row];
        }
    }
    return @{@"status":@"sampled",@"generation":@(state.generation),@"section_count":@(count),
        @"column_navigation":@{@"hooks":@(RVHomeHooksReady),@"attached":@(grid!=nil),
            @"stage":grid.stage ?: @"inactive",@"columns":@(RVHomeColumns(view)),@"maximum":@(RVHomeMaxColumns(view)),
            @"requests":@(grid.requests),@"videos":@(grid.lastVideoCount),@"paired":@(grid.plan.pairs),
            @"animated_cards":@(grid.animatedCards),@"compact_cards":@(grid.compactCards),
            @"moved_menus":@(grid.movedMenus),@"pinch_updates":@(grid.previewSteps),
            @"live_labels":@(grid.liveLabels),
            @"anchored_overlays":@(grid.anchoredOverlays),@"measured_targets":@(grid.measuredTargets),
            @"tracking_frames":@(grid.trackedFrames),@"displayed_width_changes":@(grid.presentedSteps),
            @"flick_snaps":@(grid.flicks),@"completed_snaps":@(grid.completedSnaps),
            @"touch_updates":@(grid.touchUpdates),@"preview_retries":@(grid.previewRetries),
            @"pinch_pairs":@(grid.pinchPairs),@"pinch_starts":@(grid.pinchStarts),
            @"inline_touches":@(grid.inlineTouches),@"control_exclusions":@(grid.controlExclusions),
            @"interrupted_snaps":@(grid.interruptedSnaps),
            @"recognition_ms":RVHomeMetric(grid.recognitionMS),@"first_preview_ms":RVHomeMetric(grid.firstPreviewMS),
            @"plan_ms":RVHomeMetric(grid.planMS),
            @"settle_steps":@(grid.settleSteps),@"interactive_fraction":RVHomeMetric(grid.lastInteractiveFraction),
            @"expired_snaps":@(grid.expiredSnaps),@"snap_target":@(grid.snapTarget),
            @"release_travel":RVHomeMetric(grid.releaseTravel),@"release_velocity":RVHomeMetric(grid.releaseVelocity),
            @"displayed_width":@(grid.displayedWidth),
            @"advancing_steps":@(grid.advancingSteps),@"returning_steps":@(grid.returningSteps),
            @"preview_videos":@(grid.previewVideos),@"incoming_videos":@(grid.enteringVideos),
            @"native_preview_heights":@(grid.measuredHeights),
            @"visible_titles":@(grid.visibleTitles),@"reclaimed_text":@(grid.reclaimedText),
            @"inline_fits":@(grid.inlineFits),@"inline_canvas":RVHomeInlineReport(grid),
            @"inline_views":RVHomeInlineTree(grid),
            @"inline_box_fits":@(grid.inlineBoxFits),
            @"reattached_text":@(grid.reattachedText),
            @"mounted_incoming":@(grid.mountedVideos),@"compared_videos":@(grid.endpointChecks),
            @"missing_videos":@(grid.missingVideos),@"max_endpoint_error":@(grid.endpointError),
            @"inspected_cards":@(grid.inspectedCards),@"card_stage":grid.cardStage ?: @"none",
            @"projection":grid.projection ?: @"none"},
        @"model_sections":@(sections.count),@"collection":NSStringFromClass(view.class),
        @"layout":NSStringFromClass(view.collectionViewLayout.class) ?: @"none",
        @"offset_y":RVHomeMetric(view.contentOffset.y),@"content_height":RVHomeMetric(view.contentSize.height),
        @"viewport_height":RVHomeMetric(view.bounds.size.height),@"visible_count":@(visible.count),@"items":items};
}
