// SPDX-License-Identifier: MIT
// Build from a complete native pass. Never ask Texture to manufacture nodes.
// Rect queries, direct item lookups and the scroll extent use the same plan.
static IMP RVHomeOriginalRect,RVHomeOriginalSize;
static RVHomePlan *RVHomeProject(RVHomeState *state,RVHomeMeasure *m,NSArray *source,CGSize size,BOOL predict) {
    UICollectionView *list=state.list;
    if (![source isKindOfClass:NSArray.class] || !source.count || source.count>20000) return nil;
    NSMutableArray<UICollectionViewLayoutAttributes *> *cells=[NSMutableArray array],*extras=[NSMutableArray array];
    for (UICollectionViewLayoutAttributes *attr in source) {
        if (attr.representedElementCategory!=UICollectionElementCategoryCell) [extras addObject:attr];
        else [cells addObject:attr];
    }
    if (!cells.count) return nil;
    [cells sortUsingComparator:^NSComparisonResult(UICollectionViewLayoutAttributes *a,UICollectionViewLayoutAttributes *b) {
        return [a.indexPath compare:b.indexPath];
    }];
    // Preserve real section insets and supplementary gaps as full-width bands.
    // Empty separator entries remain addressable at their original paths.
    NSUInteger capacity=2*cells.count;
    NSMutableData *input=[NSMutableData dataWithLength:capacity*sizeof(HCItem)];
    NSMutableData *output=[NSMutableData dataWithLength:capacity*sizeof(HCFrame)];
    NSMutableData *slots=[NSMutableData dataWithLength:cells.count*sizeof(NSUInteger)];
    HCItem *items=input.mutableBytes;HCFrame *frames=output.mutableBytes;
    NSUInteger *indices=slots.mutableBytes,count=0,tiles=0;
    CGFloat last=0;
    for (NSUInteger i=0;i<cells.count;i++) {
        UICollectionViewLayoutAttributes *a=cells[i];CGRect f=a.frame;
        if (!isfinite(f.origin.y) || !isfinite(f.size.height) || f.size.height<0 ||
            f.origin.y<last-1 || (i && [a.indexPath isEqual:cells[i-1].indexPath])) return nil;
        HCRole role=(HCRole)[m.roles[a.indexPath] integerValue];
        CGFloat gap=f.origin.y-last;
        if (gap>0.5) items[count++]=(HCItem){HCFull,gap};
        // Single-item structural separators on this layout can be native
        // cells without an Elements resource. Never infer a video from size.
        if (role==HCFull && f.size.height<=8.01 && f.size.width>=m.width-1) role=HCSpacer;
        if (role==HCSpacer && f.size.height>24) role=HCFull;
        if (role==HCVideo) {
            // Don't publish narrow attributes while the backing node is
            // still measured at its old width.
            if (!predict && fabs(f.size.width-hcWidth(m.width,m.columns))>1.1) {
                // Retain a previous projection only for an unchanged set
                // of paths. Never answer an insert with stale attributes.
                RVHomePlan *prior=state.plan;
                if (prior) {
                    if (prior.cells.count!=cells.count) return nil;
                    for (UICollectionViewLayoutAttributes *cell in cells)
                        if (!prior.cells[cell.indexPath]) return nil;
                }
                state.projection=@"waiting_for_tile_width";return nil;
            }
            tiles++;
        }
        indices[i]=count;
        CGFloat h=f.size.height;
        if (predict && role==HCVideo) {
            NSNumber *measured=m.heights[a.indexPath];
            h=measured ? measured.doubleValue : hcProjectedHeight(f.size.width,h,hcWidth(m.width,m.columns),m.columns);
        }
        items[count++]=(HCItem){role,MAX(.01,h)};
        last=CGRectGetMaxY(f);
    }
    double height=0;
    if (!tiles) return nil;
    if (m.columns==1) {
        for (NSUInteger i=0;i<count;i++) {
            frames[i]=(HCFrame){0,height,m.width,items[i].height};height+=items[i].height;
        }
    } else if (!hcPlan(items,count,m.width,m.columns,frames,&height)) return nil;
    NSMutableArray *all=[NSMutableArray arrayWithCapacity:source.count];
    NSMutableDictionary *lookup=[NSMutableDictionary dictionaryWithCapacity:cells.count];
    BOOL rtl=list.effectiveUserInterfaceLayoutDirection==UIUserInterfaceLayoutDirectionRightToLeft;
    NSUInteger pairs=0;
    for (NSUInteger i=0;i<cells.count;i++) {
        UICollectionViewLayoutAttributes *a=[cells[i] copy];
        NSUInteger j=indices[i];HCFrame p=frames[j];
        CGRect f=a.frame;f.origin.y=p.y;
        if (items[j].role!=HCFull) {
            if (items[j].role==HCVideo && p.x>8.5) pairs++;
            f.origin.x=rtl ? m.width-p.x-p.w : p.x;
            f.size.width=p.w;f.size.height=p.h;
        }
        a.frame=f;lookup[a.indexPath]=a;[all addObject:a];
    }
    // Preserve each header/footer/decoration's original offset in the gap
    // before its next cell. A trailing footer follows the new content end.
    for (UICollectionViewLayoutAttributes *original in extras) {
        UICollectionViewLayoutAttributes *a=[original copy];CGRect f=a.frame;
        NSUInteger lo=0,hi=cells.count;
        while (lo<hi) {
            NSUInteger mid=lo+(hi-lo)/2;
            if (CGRectGetMaxY(cells[mid].frame)<=f.origin.y+.01) lo=mid+1;else hi=mid;
        }
        f.origin.y+=lo<cells.count ? frames[indices[lo]].y-cells[lo].frame.origin.y : height-last;
        a.frame=f;[all addObject:a];
    }
    RVHomePlan *plan=[RVHomePlan new];
    plan.size=CGSizeMake(size.width,height+MAX(0,size.height-last));
    plan.cells=lookup;plan.all=all;plan.pairs=pairs;
    if (!predict) state.projection=pairs ? @"paired" : @"no_adjacent_tiles";
    return plan;
}
static NSArray *RVHomeNativePass(UICollectionViewLayout *layout,CGSize *size) {
    *size=((CGSize(*)(id,SEL))RVHomeOriginalSize)(layout,@selector(collectionViewContentSize));
    if (!isfinite(size->height) || size->height<=0 || !isfinite(size->width) || size->width<=0) return nil;
    CGRect bounds=CGRectMake(0,0,ceil(size->width),ceil(size->height)+1);
    return ((id(*)(id,SEL,CGRect))RVHomeOriginalRect)(layout,@selector(layoutAttributesForElementsInRect:),bounds);
}
static RVHomePlan *RVHomeBuildPlan(RVHomeState *state,UICollectionViewLayout *layout) {
    RVHomeMeasure *m=state.measure;
    state.projection=@"waiting_for_native_layout";
    if (!m || !state.list || !m.videos || fabs(m.width-RVHomeWidth(state.list))>1) return nil;
    CGSize size;
    NSArray *source=RVHomeNativePass(layout,&size);
    return RVHomeProject(state,m,source,size,NO);
}
// During a pinch, only temporarily reposition incoming, offscreen paths.
// UIKit still owns cell creation, reuse, data source calls and display.
static NSDictionary *RVHomeMounts(id layout) {
    if (!NSThread.isMainThread) return nil;
    RVHomeState *state=RVHomeGet(layout);
    return state && !state.busy && !state.dirty && state.layout==layout ? state.mounts : nil;
}
static NSArray *RVHomeMountedAttributes(NSArray *source,NSDictionary *mounts,CGRect rect) {
    if (!mounts.count) return source;
    NSMutableArray *result=[NSMutableArray array];
    for (UICollectionViewLayoutAttributes *a in source)
        if (a.representedElementCategory!=UICollectionElementCategoryCell || !mounts[a.indexPath])
            [result addObject:a];
    for (UICollectionViewLayoutAttributes *a in mounts.allValues)
        if (CGRectIntersectsRect(a.frame,rect)) [result addObject:[a copy]];
    return result;
}
static RVHomeState *RVHomeLayoutState(id layout) {
    if (!NSThread.isMainThread) return nil;
    RVHomeState *state=RVHomeGet(layout);
    if (!state || state.busy || !state.measure || state.layout!=layout || !state.owner || !state.list) return nil;
    return state;
}
static BOOL RVHomeInstallLayout(void) {
    NSString *cls=@"YTTopAlignGridCollectionViewLayout";
    BOOL ready=RVHook(cls,@"collectionViewContentSize",@"{CGSize=dd}@:",NO,^id(IMP original,SEL sel) {
        RVHomeOriginalSize=original;
        return ^CGSize(id layout) {
            RVHomePlan *plan=RVHomeLayoutState(layout).plan;
            return plan ? plan.size : ((CGSize(*)(id,SEL))original)(layout,sel);
        };
    });
    ready &= RVHook(cls,@"layoutAttributesForElementsInRect:",@"@@:{CGRect={CGPoint=dd}{CGSize=dd}}",NO,^id(IMP original,SEL sel) {
        RVHomeOriginalRect=original;
        return ^id(id layout,CGRect rect) {
            RVHomePlan *plan=RVHomeLayoutState(layout).plan;
            NSDictionary *mounts=RVHomeMounts(layout);
            if (!plan) return RVHomeMountedAttributes(((id(*)(id,SEL,CGRect))original)(layout,sel,rect),mounts,rect);
            NSMutableArray *attrs=[NSMutableArray array];
            for (UICollectionViewLayoutAttributes *a in plan.all)
                if (CGRectIntersectsRect(a.frame,rect)) [attrs addObject:[a copy]];
            return RVHomeMountedAttributes(attrs,mounts,rect);
        };
    });
    ready &= RVHook(cls,@"layoutAttributesForItemAtIndexPath:",@"@@:@",NO,^id(IMP original,SEL sel) {
        return ^id(id layout,NSIndexPath *path) {
            UICollectionViewLayoutAttributes *a=RVHomeMounts(layout)[path] ?: RVHomeLayoutState(layout).plan.cells[path];
            return a ? [a copy] : ((id(*)(id,SEL,id))original)(layout,sel,path);
        };
    });
    for (NSString *name in @[@"layoutAttributesForSupplementaryViewOfKind:atIndexPath:",@"layoutAttributesForDecorationViewOfKind:atIndexPath:"]) {
        ready &= RVHook(cls,name,@"@@:@@",NO,^id(IMP original,SEL sel) {
            return ^id(id layout,NSString *kind,NSIndexPath *path) {
                for (UICollectionViewLayoutAttributes *a in RVHomeLayoutState(layout).plan.all)
                    if ([a.representedElementKind isEqual:kind] && [a.indexPath isEqual:path]) return [a copy];
                return ((id(*)(id,SEL,id,id))original)(layout,sel,kind,path);
            };
        });
    }
    ready &= RVHook(cls,@"bottomYForIndexPath:",@"d@:@",NO,^id(IMP original,SEL sel) {
        return ^double(id layout,NSIndexPath *path) {
            UICollectionViewLayoutAttributes *a=RVHomeLayoutState(layout).plan.cells[path];
            return a ? CGRectGetMaxY(a.frame) : ((double(*)(id,SEL,id))original)(layout,sel,path);
        };
    });
    ready &= RVHook(cls,@"prepareLayout",@"v@:",NO,^id(IMP original,SEL sel) {
        return ^(id layout) {
            RVHomeState *s=RVHomeLayoutState(layout);
            if (!s) { ((void(*)(id,SEL))original)(layout,sel);return; }
            // UIKit may ask for another pass while Texture still reports
            // old widths. Publish a whole pass, never a temporary nil plan
            // for a previously committed, unchanged item map.
            s.busy=YES;
            @try {
                ((void(*)(id,SEL))original)(layout,sel);
                @try {
                    RVHomePlan *next=RVHomeBuildPlan(s,layout);
                    if (next || s.dirty || ![s.projection isEqual:@"waiting_for_tile_width"]) s.plan=next;
                }
                @catch (NSException *ex) { s.stage=@"projection_unavailable"; }
            } @finally { s.busy=NO; }
            if (!s.plan.pairs && !s.checking && !s.dirty) RVHomeVerify(s);
        };
    });
    return ready;
}
