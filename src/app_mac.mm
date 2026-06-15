#import <Cocoa/Cocoa.h>

#include "nes.hpp"

#include <exception>
#include <iostream>
#include <memory>
#include <string>

namespace {
std::unique_ptr<NES> gNes;
NSTimer* gTimer = nil;

Controller::Button buttonForKey(NSString* key, bool& handled) {
  handled = true;
  if ([key isEqualToString:@"x"] || [key isEqualToString:@"X"]) return Controller::A;
  if ([key isEqualToString:@"z"] || [key isEqualToString:@"Z"]) return Controller::B;
  if ([key isEqualToString:@"\r"]) return Controller::Start;
  if ([key isEqualToString:@" "]) return Controller::Select;
  handled = false;
  return Controller::A;
}

Controller::Button buttonForKeyCode(unsigned short keyCode, bool& handled) {
  handled = true;
  switch (keyCode) {
    case 123: return Controller::Left;
    case 124: return Controller::Right;
    case 125: return Controller::Down;
    case 126: return Controller::Up;
    default:
      handled = false;
      return Controller::A;
  }
}
}

@interface NESView : NSView
@end

@implementation NESView

- (BOOL)acceptsFirstResponder {
  return YES;
}

- (void)viewDidMoveToWindow {
  [self.window makeFirstResponder:self];
}

- (void)drawRect:(NSRect)dirtyRect {
  (void)dirtyRect;
  [[NSColor blackColor] setFill];
  NSRectFill(self.bounds);

  if (!gNes) {
    return;
  }

  const auto& frame = gNes->frame();

  CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
  CGDataProviderRef provider = CGDataProviderCreateWithData(
      nullptr, frame.data(), frame.size(), nullptr);
  CGImageRef image = CGImageCreate(
      256, 240, 8, 24, 256 * 3, colorSpace,
      kCGBitmapByteOrderDefault, provider, nullptr, false,
      kCGRenderingIntentDefault);

  CGContextRef context = [[NSGraphicsContext currentContext] CGContext];
  CGContextSetInterpolationQuality(context, kCGInterpolationNone);
  CGContextDrawImage(context, self.bounds, image);

  CGImageRelease(image);
  CGDataProviderRelease(provider);
  CGColorSpaceRelease(colorSpace);
}

- (void)keyDown:(NSEvent*)event {
  bool handled = false;
  Controller::Button button = buttonForKeyCode(event.keyCode, handled);
  if (!handled) {
    NSString* key = event.charactersIgnoringModifiers;
    button = buttonForKey(key != nil ? key : @"", handled);
  }
  if (handled && gNes) {
    gNes->setButton(button, true);
  } else {
    [super keyDown:event];
  }
}

- (void)keyUp:(NSEvent*)event {
  bool handled = false;
  Controller::Button button = buttonForKeyCode(event.keyCode, handled);
  if (!handled) {
    NSString* key = event.charactersIgnoringModifiers;
    button = buttonForKey(key != nil ? key : @"", handled);
  }
  if (handled && gNes) {
    gNes->setButton(button, false);
  } else {
    [super keyUp:event];
  }
}

@end

@interface AppDelegate : NSObject <NSApplicationDelegate>
@property(nonatomic, strong) NSWindow* window;
@property(nonatomic, strong) NESView* nesView;
@end

@implementation AppDelegate

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
  (void)notification;

  NSRect frame = NSMakeRect(0, 0, 768, 720);
  self.window = [[NSWindow alloc]
      initWithContentRect:frame
                styleMask:(NSWindowStyleMaskTitled |
                           NSWindowStyleMaskClosable |
                           NSWindowStyleMaskMiniaturizable)
                  backing:NSBackingStoreBuffered
                    defer:NO];
  self.window.title = @"NES Emulator";
  self.window.aspectRatio = NSMakeSize(256, 240);

  self.nesView = [[NESView alloc] initWithFrame:frame];
  self.nesView.wantsLayer = YES;
  self.nesView.layer.magnificationFilter = kCAFilterNearest;
  self.window.contentView = self.nesView;
  [self.window center];
  [self.window makeKeyAndOrderFront:nil];

  gTimer = [NSTimer scheduledTimerWithTimeInterval:(1.0 / 60.0)
                                           repeats:YES
                                             block:^(NSTimer* timer) {
    (void)timer;
    if (gNes) {
      gNes->runFrame();
      [self.nesView setNeedsDisplay:YES];
    }
  }];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
  (void)sender;
  return YES;
}

- (void)applicationWillTerminate:(NSNotification*)notification {
  (void)notification;
  [gTimer invalidate];
  gTimer = nil;
}

@end

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " ROM.nes\n"
              << "Controls: arrows = D-pad, X = A, Z = B, Enter = Start, Space = Select\n";
    return 1;
  }

  try {
    auto cartridge = Cartridge::load(argv[1]);
    std::cout << "Loaded ROM\n"
              << "  Mapper: " << cartridge.mapper() << "\n"
              << "  PRG banks: " << cartridge.prgBanks() << "\n"
              << "  CHR banks: " << cartridge.chrBanks()
              << (cartridge.usesChrRam() ? " (CHR RAM)" : "") << "\n"
              << "  Mirroring: " << cartridge.mirroringName() << "\n";
    gNes = std::make_unique<NES>(std::move(cartridge));
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }

  @autoreleasepool {
    NSApplication* app = [NSApplication sharedApplication];
    [app setActivationPolicy:NSApplicationActivationPolicyRegular];
    AppDelegate* delegate = [[AppDelegate alloc] init];
    app.delegate = delegate;
    [app activateIgnoringOtherApps:YES];
    [app run];
  }

  return 0;
}
