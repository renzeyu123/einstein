import AppKit
for name in CommandLine.arguments.dropFirst() {
 let u=URL(fileURLWithPath:name)
 let image=NSImage(contentsOf:u)!
 let size=image.size
 let rep=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:Int(size.width)*2,pixelsHigh:Int(size.height)*2,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
 rep.size=size
 NSGraphicsContext.saveGraphicsState()
 NSGraphicsContext.current=NSGraphicsContext(bitmapImageRep:rep)!
 image.draw(in:NSRect(origin:.zero,size:size))
 NSGraphicsContext.restoreGraphicsState()
 try rep.representation(using:.png,properties:[:])!.write(to:u.deletingPathExtension().appendingPathExtension("png"))
}
