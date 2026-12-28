// SPDX-License-Identifier: MIT
// 21.39.4 applyMutationOperation:error: (0x10424fa3c) dispatches each
// operation inside a native batch. Filter its renderer arguments at the
// following leaves, not both the batch and the leaves. Native code retains
// the original operation objects, index arithmetic, undo and completion.
static id RVAdMutationInput(id owner,id input,NSString *route) {
    BOOL legacy=[route isEqualToString:@"insert_sections"] || [route isEqualToString:@"insert_contents"];
    if (!input || (!RVEnabled(@"feed_ads") && !(legacy && RVEnabled(@"hide_shorts")))) return input;
    RVAdFeedWalk *walk=RVAdNewWalk(owner,NO,route);
    walk.mutationRoute=route;
    walk.preserveLegacyCompaction=legacy;
    id result=[input isKindOfClass:NSArray.class] ?
        RVAdFilterEntries(input,0,walk) : RVAdFilterModel(input,0,walk);
    if (result!=input) RVDisplayEvent(walk.state,@"mutation_payload_changed",1);
    return result;
}

static void RVAdMutationForwarded(id owner,NSString *route,NSString *event) {
    RVAdDisplayState *state=RVDisplayState(owner,NO);
    RVDisplayEvent(state,event,1);
    RVDisplayCapture(state,route);
}

static void RVInstallAdMutations(void) {
    // YTIInsertSectionOperation.contentsArray is flattened before either call.
    RVAdHook(@"YTInnerTubeCollectionViewController",@"insertSections:byPosition:error:",@"B@:@i^@",NO,^id(IMP original,SEL sel) {
        return ^BOOL(id owner,id entries,int position,id __autoreleasing *error) {
            id filtered=RVAdMutationInput(owner,entries,@"insert_sections");
            BOOL result=((BOOL(*)(id,SEL,id,int,id __autoreleasing *))original)(owner,sel,filtered,position,error);
            RVDisplayValue(RVDisplayState(owner,NO),@"native_insert_succeeded",@(result));
            RVAdMutationForwarded(owner,@"insert_sections",@"original_insert_sections_forwarded");
            return result;
        };
    });
    RVAdHook(@"YTInnerTubeCollectionViewController",@"insertSections:byRelativePositionInSectionList:error:",@"B@:@@^@",NO,^id(IMP original,SEL sel) {
        return ^BOOL(id owner,id entries,id relative,id __autoreleasing *error) {
            id filtered=RVAdMutationInput(owner,entries,@"insert_relative_sections");
            BOOL result=((BOOL(*)(id,SEL,id,id,id __autoreleasing *))original)(owner,sel,filtered,relative,error);
            RVDisplayValue(RVDisplayState(owner,NO),@"native_insert_succeeded",@(result));
            RVAdMutationForwarded(owner,@"insert_relative_sections",@"original_insert_relative_sections_forwarded");
            return result;
        };
    });

    // YTIInsertItemSectionContentOperation has absolute, relative and
    // viewport branches. Only the viewport helper receives unflattened unions.
    RVAdHook(@"YTInnerTubeCollectionViewController",@"insertContents:byPosition:inSection:error:",@"@@:@i@^@",NO,^id(IMP original,SEL sel) {
        return ^id(id owner,id entries,int position,id section,id __autoreleasing *error) {
            id filtered=RVAdMutationInput(owner,entries,@"insert_contents");
            id result=((id(*)(id,SEL,id,int,id,id __autoreleasing *))original)(owner,sel,filtered,position,section,error);
            RVDisplayValue(RVDisplayState(owner,NO),@"native_insert_result_present",@(result!=nil));
            RVAdMutationForwarded(owner,@"insert_contents",@"original_insert_contents_forwarded");
            return result;
        };
    });
    RVAdHook(@"YTInnerTubeCollectionViewController",@"insertContents:byRelativePosition:toTargetId:inSection:error:",@"@@:@i@@^@",NO,^id(IMP original,SEL sel) {
        return ^id(id owner,id entries,int position,id target,id section,id __autoreleasing *error) {
            id filtered=RVAdMutationInput(owner,entries,@"insert_relative_contents");
            id result=((id(*)(id,SEL,id,int,id,id,id __autoreleasing *))original)(owner,sel,filtered,position,target,section,error);
            RVDisplayValue(RVDisplayState(owner,NO),@"native_insert_result_present",@(result!=nil));
            RVAdMutationForwarded(owner,@"insert_relative_contents",@"original_insert_relative_contents_forwarded");
            return result;
        };
    });
    RVAdHook(@"YTInnerTubeCollectionViewController",@"insertBelowVisibleSectionInternal:",@"@@:@",NO,^id(IMP original,SEL sel) {
        return ^id(id owner,id contents) {
            id filtered=RVAdMutationInput(owner,contents,@"insert_viewport_contents");
            id result=((id(*)(id,SEL,id))original)(owner,sel,filtered);
            RVAdMutationForwarded(owner,@"insert_viewport_contents",@"original_insert_viewport_contents_forwarded");
            return result;
        };
    });

    // Forward replacement keys and source entries unmodified. Keep the native
    // error from handleReplaceSection:error: (0x104250138, "Unimplemented."
    // on this binary). Existing direct and group edits have working consumers.
    RVAdHook(@"YTInnerTubeCollectionViewController",@"replaceEntry:withReplacementRenderer:inSectionController:undoKey:operation:",@"@@:@@@@@",NO,^id(IMP original,SEL sel) {
        return ^id(id owner,id entry,id replacement,id section,id undo,id operation) {
            id filtered=RVAdMutationInput(owner,replacement,@"replace_entry");
            id result=((id(*)(id,SEL,id,id,id,id,id))original)(owner,sel,entry,filtered,section,undo,operation);
            RVAdMutationForwarded(owner,@"replace_entry",@"original_replace_forwarded");
            return result;
        };
    });
    RVAdHook(@"YTInnerTubeCollectionViewController",@"replaceSectionController:withItemSectionRenderer:",@"v@:@@",NO,^id(IMP original,SEL sel) {
        return ^(id owner,id section,id replacement) {
            id filtered=RVAdMutationInput(owner,replacement,@"replace_section");
            ((void(*)(id,SEL,id,id))original)(owner,sel,section,filtered);
            RVAdMutationForwarded(owner,@"replace_section",@"original_replace_section_forwarded");
        };
    });
    RVAdHook(@"YTInnerTubeCollectionViewController",@"removeSectionsWithGroupIDs:startingWithTargetID:replaceWithSectionRenderer:undoKey:error:",@"B@:@@@@^@",NO,^id(IMP original,SEL sel) {
        return ^BOOL(id owner,id groups,id target,id replacement,id undo,id __autoreleasing *error) {
            id filtered=RVAdMutationInput(owner,replacement,@"replace_group_sections");
            BOOL result=((BOOL(*)(id,SEL,id,id,id,id,id __autoreleasing *))original)(owner,sel,groups,target,filtered,undo,error);
            RVAdMutationForwarded(owner,@"replace_group_sections",@"original_replace_group_sections_forwarded");
            return result;
        };
    });
    RVAdHook(@"YTInnerTubeCollectionViewController",@"removeItemsWithGroupIds:startingWithTargetId:replaceWithRenderer:undoKey:error:",@"@@:@@@@^@",NO,^id(IMP original,SEL sel) {
        return ^id(id owner,id groups,id target,id replacement,id undo,id __autoreleasing *error) {
            id filtered=RVAdMutationInput(owner,replacement,@"replace_group_items");
            id result=((id(*)(id,SEL,id,id,id,id,id __autoreleasing *))original)(owner,sel,groups,target,filtered,undo,error);
            RVAdMutationForwarded(owner,@"replace_group_items",@"original_replace_group_items_forwarded");
            return result;
        };
    });
}
