// Render the packaged icon without launching the app or loading test fixtures.
#import <AppKit/AppKit.h>

int main(void) {
    @autoreleasepool {
        NSImage *art=[[NSImage alloc] initWithContentsOfFile:@"Design/Assets/Cloudy-App-Icon@2x.avif"];
        if(!art)abort();
        for (NSNumber *size in @[@16,@32,@128,@256,@512]) for (int factor=1;factor<=2;factor++) {
            if(size.intValue==512 && factor==2)continue;
            int pixels=size.intValue*factor;
            NSBitmapImageRep *bmp=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:pixels pixelsHigh:pixels
                bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
            [NSGraphicsContext saveGraphicsState];
            NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithBitmapImageRep:bmp];
            NSAffineTransform *t=[NSAffineTransform transform]; [t translateXBy:0 yBy:pixels];[t scaleXBy:pixels/100.0 yBy:-pixels/100.0];[t concat];
            NSBezierPath *tile=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(9,9,82,82) xRadius:19 yRadius:19];
            [tile addClip];NSGraphicsContext.currentContext.imageInterpolation=NSImageInterpolationHigh;
            NSAffineTransform *flip=[NSAffineTransform transform];[flip translateXBy:0 yBy:100];[flip scaleXBy:1 yBy:-1];[flip concat];
            [art drawInRect:NSMakeRect(9,9,82,82) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
            [NSGraphicsContext restoreGraphicsState];
            NSString *file=[NSString stringWithFormat:@"build/Cloudy.iconset/icon_%@x%@%@.png",size,size,factor==1?@"":@"@2x"];
            if(![[bmp representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:file atomically:YES])return 1;
        }
    }
    return 0;
}
