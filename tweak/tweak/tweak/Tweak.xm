#import <UIKit/UIKit.h>
#import <Foundation/Foundation.h>
#include "ff_game.h"
#include <unistd.h>

extern "C" void ff_worker_start(void);
extern "C" void ff_ui_install(void);
extern "C" void ff_boot(void);

static void ff_start_sequence(void) {
    BOOL ok = NO;
    for (int i = 0; i < 120; i++) {
        ff_boot();
        if (ff::resolved()) { ok = YES; break; }
        usleep(1000 * 1000);
    }
    if (!ok) return;
    ff_worker_start();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(3 * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{ ff_ui_install(); });
}

%ctor {
    if (objc_getClass("UIApplication")) {
        [[NSNotificationCenter defaultCenter] addObserverForName:UIApplicationDidBecomeActiveNotification
                                                          object:nil
                                                           queue:[NSOperationQueue mainQueue]
                                                      usingBlock:^(NSNotification* n) {
            static dispatch_once_t once;
            dispatch_once(&once, ^{
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(5 * NSEC_PER_SEC)),
                               dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
                    ff_start_sequence();
                });
            });
        }];
    }
}
