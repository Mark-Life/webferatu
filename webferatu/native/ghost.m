#include "panel.h"
#import <QuartzCore/QuartzCore.h>

@interface WFGhost ()
@property (nonatomic) CALayer *around;
@property (nonatomic) CAShapeLayer *arrow;
@end
@implementation WFGhost
- (BOOL)isFlipped { return YES; }
- (NSView *)hitTest:(NSPoint)p { return nil; }
- (instancetype)initWithFrame:(NSRect)r {
    if (!(self = [super initWithFrame:r])) return nil;
    self.wantsLayer = YES; self.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    self.around = [CALayer layer]; self.arrow = [CAShapeLayer layer];
    CGColorRef color = NSColor.controlAccentColor.CGColor;
    self.around.borderColor = color; self.around.borderWidth = 2; self.around.cornerRadius = 4;
    CGMutablePathRef p = CGPathCreateMutable();
    CGPoint shape[] = { { 0, 0 }, { 0, 19 }, { 4.6, 14.6 }, { 7.8, 21.5 }, { 11, 20 }, { 7.9, 13.4 }, { 14, 13 } };
    CGPathAddLines(p, NULL, shape, sizeof shape / sizeof *shape); CGPathCloseSubpath(p);
    self.arrow.path = p; CGPathRelease(p);
    self.arrow.fillColor = color; self.arrow.strokeColor = NSColor.whiteColor.CGColor; self.arrow.lineWidth = 1.5; self.arrow.lineJoin = kCALineJoinRound;
    self.arrow.shadowOpacity = 0.35; self.arrow.shadowRadius = 2; self.arrow.shadowOffset = CGSizeMake(0, 1);
    self.arrow.position = CGPointMake(NSMidX(r), NSMidY(r));
    [self.layer addSublayer:self.around]; [self.layer addSublayer:self.arrow];
    return self;
}
- (void)go:(NSPoint)at around:(NSRect)r {
    [CATransaction begin]; [CATransaction setAnimationDuration:WF_MOVES]; [CATransaction setDisableActions:NO];
    self.arrow.position = at; self.around.frame = NSInsetRect(r, -3, -3);
    [CATransaction commit];
}
@end
