#import <AppKit/AppKit.h>

namespace kellogg::platform::detail {

void ActivateAppForDialog() noexcept {
  @autoreleasepool {
    if (NSApp == nil) {
      return;
    }

    if (@available(macOS 14.0, *)) {
      [NSApp activate];
    } else {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
      [NSApp activateIgnoringOtherApps:YES];
#pragma clang diagnostic pop
    }
  }
}

}  // namespace kellogg::platform::detail
