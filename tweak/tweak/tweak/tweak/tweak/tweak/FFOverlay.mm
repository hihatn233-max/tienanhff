#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include "ff_game.h"

extern "C" {
    void ff_set_flag(int id, int on);
    void ff_set_fov(float px);
    void ff_set_smooth(float t);
    int  ff_copy_snapshot(ff::Entity* out, int maxN);
    void ff_dump(const char* ns, const char* path);
}

static ff::Entity gBuf[128];
static UIColor* colorFor(const ff::Entity& e) {
    ff::Settings& s = ff::settings();
    if (e.team >= 0 && e.team == s.teamLocal) return [UIColor colorWithRed:0.25 green:1 blue:0.35 alpha:1];
    return [UIColor colorWithRed:1 green:0.30 blue:0.30 alpha:1];
}

@interface FFDrawView : UIView
@end

@implementation FFDrawView {
    CADisplayLink* _link;
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    self.backgroundColor = [UIColor clearColor];
    self.opaque = NO;
    self.userInteractionEnabled = NO;
    self.contentScaleFactor = [UIScreen mainScreen].scale;
    self.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick)];
    [_link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    return self;
}

- (void)tick { [self setNeedsDisplay]; }

- (void)drawRect:(CGRect)rect {
    ff::Settings& cfg = ff::settings();
    if (!cfg.esp) return;
    int n = ff_copy_snapshot(gBuf, 128);
    if (n <= 0) return;

    CGFloat s = [UIScreen mainScreen].scale;
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGContextSetLineWidth(ctx, 1.2);
    UIFont* f = [UIFont boldSystemFontOfSize:10];

    for (int i = 0; i < n; i++) {
        const ff::Entity& e = gBuf[i];
        if (!e.onscreen || e.dead) continue;
        if (cfg.skipTeam && e.team >= 0 && e.team == cfg.teamLocal) continue;
        if (cfg.onlyVisible && !e.visible) continue;

        CGFloat hx = e.sx / s, hy = e.sy / s;
        CGFloat fx = e.fsx / s, fy = e.fsy / s;
        if (fx < -50 || fy < -50 || fx > self.bounds.size.width + 50 || fy > self.bounds.size.height + 50) continue;

        CGFloat h = MAX(6.0, fy - hy);
        CGFloat w = h * 0.42;
        CGRect box = CGRectMake((hx + fx) / 2 - w / 2, hy, w, h);

        UIColor* col = colorFor(e);
        [col setStroke];
        if (cfg.box) {
            CGContextStrokeRect(ctx, box);
            CGContextSetLineWidth(ctx, 2.0);
            CGFloat c = MIN(6.0, w * 0.3);
            CGContextMoveToPoint(ctx, box.origin.x, box.origin.y + c);
            CGContextAddLineToPoint(ctx, box.origin.x, box.origin.y);
            CGContextAddLineToPoint(ctx, box.origin.x + c, box.origin.y);
            CGContextMoveToPoint(ctx, CGRectGetMaxX(box) - c, box.origin.y);
            CGContextAddLineToPoint(ctx, CGRectGetMaxX(box), box.origin.y);
            CGContextAddLineToPoint(ctx, CGRectGetMaxX(box), box.origin.y + c);
            CGContextStrokePath(ctx);
            CGContextSetLineWidth(ctx, 1.2);
        }
        if (e.hp > 0) {
            float pct = e.hp > 100 ? 1.0f : e.hp / 100.0f;
            if (pct > 1) pct = 1;
            CGRect bar = CGRectMake(box.origin.x - 3, box.origin.y, 2, h * pct);
            [[UIColor greenColor] setFill];
            UIRectFill(bar);
        }
        CGFloat ty = box.origin.y - 12;
        if (cfg.name && e.name[0]) {
            NSString* nm = [NSString stringWithUTF8String:e.name];
            [nm drawAtPoint:CGPointMake(box.origin.x, ty)
             withAttributes:@{NSFontAttributeName: f, NSForegroundColorAttributeName: col}];
            ty += 11;
        }
    }
}
@end

@interface FFPanel : UIView
@end

@implementation FFPanel {
    UIButton* _toggle;
    UIView* _body;
    BOOL _open;
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    self.backgroundColor = [UIColor clearColor];
    [self build];
    return self;
}

- (void)build {
    _toggle = [UIButton buttonWithType:UIButtonTypeCustom];
    _toggle.frame = CGRectMake(0, 0, 44, 44);
    _toggle.backgroundColor = [UIColor colorWithWhite:0 alpha:0.55];
    _toggle.layer.cornerRadius = 22;
    [_toggle setTitle:@"Z" forState:UIControlStateNormal];
    [_toggle setTitleColor:[UIColor colorWithRed:0.3 green:0.9 blue:1 alpha:1] forState:UIControlStateNormal];
    _toggle.titleLabel.font = [UIFont boldSystemFontOfSize:20];
    [_toggle addTarget:self action:@selector(toggleBody) forControlEvents:UIControlEventTouchUpInside];
    [self addSubview:_toggle];

    _body = [[UIView alloc] initWithFrame:CGRectMake(0, 50, 210, 300)];
    _body.backgroundColor = [UIColor colorWithWhite:0 alpha:0.72];
    _body.layer.cornerRadius = 10;
    _body.hidden = YES;
    [self addSubview:_body];

    NSArray* labels = @[@"ESP", @"Box", @"Ten", @"Khoang cach", @"Aimbot", @"Bo qua dong doi", @"Chi hien khi thay"];
    for (NSUInteger i = 0; i < labels.count; i++) {
        UISwitch* sw = [[UISwitch alloc] initWithFrame:CGRectMake(120, 8 + 38 * i, 51, 31)];
        sw.transform = CGAffineTransformMakeScale(0.7, 0.7);
        sw.tag = (NSInteger)i;
        [sw addTarget:self action:@selector(switchChanged:) forControlEvents:UIControlEventValueChanged];
        [_body addSubview:sw];

        UILabel* lb = [[UILabel alloc] initWithFrame:CGRectMake(10, 12 + 38 * i, 110, 22)];
        lb.text = labels[i];
        lb.textColor = [UIColor whiteColor];
        lb.font = [UIFont systemFontOfSize:12];
        [_body addSubview:lb];
    }
    ff::Settings& c = ff::settings();
    [(UISwitch*)[_body viewWithTag:0] setOn:c.esp];
    [(UISwitch*)[_body viewWithTag:1] setOn:c.box];
    [(UISwitch*)[_body viewWithTag:2] setOn:c.name];
    [(UISwitch*)[_body viewWithTag:3] setOn:c.dist];
    [(UISwitch*)[_body viewWithTag:4] setOn:c.aim];
    [(UISwitch*)[_body viewWithTag:5] setOn:c.skipTeam];
    [(UISwitch*)[_body viewWithTag:6] setOn:c.onlyVisible];

    UILabel* fovLb = [[UILabel alloc] initWithFrame:CGRectMake(10, 8 + 38 * labels.count, 180, 18)];
    fovLb.text = @"FOV aim";
    fovLb.textColor = [UIColor whiteColor];
    fovLb.font = [UIFont systemFontOfSize:12];
    [_body addSubview:fovLb];

    UISlider* fov = [[UISlider alloc] initWithFrame:CGRectMake(10, 26 + 38 * labels.count, 190, 20)];
    fov.minimumValue = 40;
    fov.maximumValue = 600;
    fov.value = c.fovPx;
    [fov addTarget:self action:@selector(fovChanged:) forControlEvents:UIControlEventValueChanged];
    [_body addSubview:fov];

    UILabel* smLb = [[UILabel alloc] initWithFrame:CGRectMake(10, 52 + 38 * labels.count, 180, 18)];
    smLb.text = @"Do muot (1 = giat ngay)";
    smLb.textColor = [UIColor whiteColor];
    smLb.font = [UIFont systemFontOfSize:12];
    [_body addSubview:smLb];

    UISlider* sm = [[UISlider alloc] initWithFrame:CGRectMake(10, 70 + 38 * labels.count, 190, 20)];
    sm.minimumValue = 0.05;
    sm.maximumValue = 1.0;
    sm.value = c.smooth;
    [sm addTarget:self action:@selector(smoothChanged:) forControlEvents:UIControlEventValueChanged];
    [_body addSubview:sm];

    UIButton* dump = [UIButton buttonWithType:UIButtonTypeSystem];
    dump.frame = CGRectMake(10, 96 + 38 * labels.count, 190, 28);
    [dump setTitle:@"Dump offset" forState:UIControlStateNormal];
    [dump addTarget:self action:@selector(doDump) forControlEvents:UIControlEventTouchUpInside];
    [_body addSubview:dump];
}

- (void)toggleBody { _open = !_open; _body.hidden = !_open; }
- (void)switchChanged:(UISwitch*)sw { ff_set_flag((int)sw.tag, sw.isOn); }
- (void)fovChanged:(UISlider*)sl { ff_set_fov(sl.value); }
- (void)smoothChanged:(UISlider*)sl { ff_set_smooth(sl.value); }
- (void)doDump {
    NSString* p = [NSTemporaryDirectory() stringByAppendingPathComponent:@"ff_dump.txt"];
    ff_dump("COW.GamePlay", [p UTF8String]);
    NSLog(@"[FF] dump -> %@", p);
}
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    UITouch* t = touches.anyObject;
    if (![t.view isDescendantOfView:_body]) {
        CGPoint p = [t locationInView:self.superview];
        self.center = p;
    } else {
        [super touchesMoved:touches withEvent:event];
    }
}
@end

extern "C" void ff_ui_install(void) {
    dispatch_async(dispatch_get_main_queue(), ^{
        UIWindow* win = nil;
        for (UIWindow* w in UIApplication.sharedApplication.windows) {
            if (w.isKeyWindow) { win = w; break; }
        }
        if (!win) win = UIApplication.sharedApplication.windows.firstObject;
        if (!win) return;

        FFDrawView* dv = [[FFDrawView alloc] initWithFrame:win.bounds];
        [win addSubview:dv];
        FFPanel* panel = [[FFPanel alloc] initWithFrame:CGRectMake(win.bounds.size.width - 64, 120, 210, 360)];
        [win addSubview:panel];
    });
}
