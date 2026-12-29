/* The Mac's screen for screenrecv_pc.py, which builds and starts this: macOS 13 or newer, ScreenCaptureKit. The system sends a picture
   when something changed, made small by the graphics chip; a screenshot of 2880 x 1800 pixels took 125 ms on an old MacBook.
     screengrab MONITOR FPS fit|fill|stretch     pictures to standard output, 396 x 224 pixels, RGB565, big-endian, until its input ends
     screengrab --test                           one made-up picture, no screen (cgos/tests/v210recvtest.py) */
import CoreMedia
import CoreVideo
import Foundation
import ScreenCaptureKit

let W = 396, H = 224

func fail(_ why: String) -> Never {
    FileHandle.standardError.write((why + "\n").data(using: .utf8)!)
    exit(1)
}

func writeAll(_ p: UnsafeRawPointer, _ n: Int) {
    var at = 0
    while at < n {
        let k = write(1, p + at, n - at)
        if k < 0 && errno == EINTR { continue }
        if k <= 0 { exit(0) }               // the program is gone
        at += k
    }
}

/* Twice the size comes in, 2 x 2 pixels are one: small text stays readable. In the middle, black around it */
final class Maker {
    let out = UnsafeMutablePointer<UInt16>.allocate(capacity: W * H)
    func send(_ base: UnsafeRawPointer, _ stride: Int, _ w: Int, _ h: Int) {
        out.initialize(repeating: 0, count: W * H)
        let nw = min(w / 2, W), nh = min(h / 2, H), x0 = (W - nw) / 2, y0 = (H - nh) / 2
        for y in 0..<nh {
            let a = (base + 2 * y * stride).assumingMemoryBound(to: UInt8.self), b = a + stride
            let o = out + (y0 + y) * W + x0
            for x in 0..<nw {
                let i = 8 * x
                let blue = (Int(a[i]) + Int(a[i + 4]) + Int(b[i]) + Int(b[i + 4]) + 2) >> 2
                let green = (Int(a[i + 1]) + Int(a[i + 5]) + Int(b[i + 1]) + Int(b[i + 5]) + 2) >> 2
                let red = (Int(a[i + 2]) + Int(a[i + 6]) + Int(b[i + 2]) + Int(b[i + 6]) + 2) >> 2
                o[x] = UInt16((red >> 3) << 11 | (green >> 2) << 5 | (blue >> 3)).bigEndian
            }
        }
        writeAll(out, W * H * 2)
    }
}

final class Grab: NSObject, SCStreamOutput, SCStreamDelegate {
    let maker = Maker()
    func stream(_ s: SCStream, didStopWithError e: Error) { fail("macOS ended the screen recording: \(e.localizedDescription)") }
    func stream(_ s: SCStream, didOutputSampleBuffer b: CMSampleBuffer, of type: SCStreamOutputType) {
        guard type == .screen, b.isValid,
              let all = CMSampleBufferGetSampleAttachmentsArray(b, createIfNecessary: false) as? [[SCStreamFrameInfo: Any]],
              let status = all.first?[.status] as? Int, status == SCFrameStatus.complete.rawValue,
              let pixels = b.imageBuffer else { return }
        CVPixelBufferLockBaseAddress(pixels, .readOnly)
        defer { CVPixelBufferUnlockBaseAddress(pixels, .readOnly) }
        guard let base = CVPixelBufferGetBaseAddress(pixels) else { return }
        maker.send(base, CVPixelBufferGetBytesPerRow(pixels), CVPixelBufferGetWidth(pixels), CVPixelBufferGetHeight(pixels))
    }
}

let args = CommandLine.arguments
if args.count == 2 && args[1] == "--test" {
    // 700 x 440: red grows to the right, green down, blue is one pixel on, one off
    let w = 700, h = 440, p = UnsafeMutablePointer<UInt8>.allocate(capacity: w * h * 4)
    for y in 0..<h { for x in 0..<w {
        let q = p + 4 * (y * w + x)
        q[0] = (x + y) & 1 == 0 ? 255 : 0; q[1] = UInt8(y / 2); q[2] = UInt8(x / 2 * 255 / 349); q[3] = 255
    } }
    Maker().send(p, w * 4, w, h)
    exit(0)
}
guard args.count == 4, let monitor = Int(args[1]), let fps = Int32(args[2]), fps > 0 else { fail("screengrab MONITOR FPS fit|fill|stretch") }

var ids = [CGDirectDisplayID](repeating: 0, count: 32), n: UInt32 = 0
guard CGGetActiveDisplayList(32, &ids, &n) == .success, monitor >= 1, monitor <= Int(n) else { fail("no such screen") }
let grab = Grab()
var running: SCStream?                      // (kept, or it ends)

Task {
    do {
        let content = try await SCShareableContent.excludingDesktopWindows(false, onScreenWindowsOnly: true)
        guard let display = content.displays.first(where: { $0.displayID == ids[monitor - 1] }) else { fail("no such screen") }
        let c = SCStreamConfiguration(), w = Double(display.width), h = Double(display.height)
        var size = (W, H)
        if args[3] == "fill" {
            let k = max(Double(W) / w, Double(H) / h), cw = Double(W) / k, ch = Double(H) / k
            c.sourceRect = CGRect(x: (w - cw) / 2, y: (h - ch) / 2, width: cw, height: ch)
        }
        else if args[3] == "fit" {
            let k = min(Double(W) / w, Double(H) / h)
            size = (Int((w * k).rounded()), Int((h * k).rounded()))
        }
        c.width = 2 * size.0
        c.height = 2 * size.1
        c.scalesToFit = true
        if #available(macOS 14.0, *) { c.preservesAspectRatio = false }     // (the size is right already)
        c.pixelFormat = kCVPixelFormatType_32BGRA
        c.minimumFrameInterval = CMTime(value: 1, timescale: fps)
        c.queueDepth = 4
        c.showsCursor = true
        let s = SCStream(filter: SCContentFilter(display: display, excludingWindows: []), configuration: c, delegate: grab)
        try s.addStreamOutput(grab, type: .screen, sampleHandlerQueue: DispatchQueue(label: "pictures", qos: .userInteractive))
        try await s.startCapture()
        running = s
    }
    catch { fail("macOS gives no pictures of the screen: \(error.localizedDescription)") }
}
Thread.detachNewThread {                    // the program ended, however it did
    while !FileHandle.standardInput.availableData.isEmpty { }
    exit(0)
}
dispatchMain()
