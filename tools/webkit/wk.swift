// wk URL SECONDS [W H DPR] : opens a page in WebKit the size of a phone, prints what it logs and what its processes hold
import Cocoa
import WebKit

final class Run: NSObject, NSApplicationDelegate, WKScriptMessageHandler, WKNavigationDelegate {
    var web: WKWebView!, win: NSWindow!
    let t0 = Date()
    let a = CommandLine.arguments
    var peak: [String: Double] = [:]
    func say(_ s: String) { print(String(format: "%6.1f  ", Date().timeIntervalSince(t0)) + s); fflush(stdout) }
    func applicationDidFinishLaunching(_ n: Notification) {
        let w = a.count > 3 ? Double(a[3])! : 390, h = a.count > 4 ? Double(a[4])! : 750, d = a.count > 5 ? a[5] : "3"
        let c = WKWebViewConfiguration()
        c.websiteDataStore = .nonPersistent()
        c.preferences.setValue(true, forKey: "developerExtrasEnabled")
        let js = """
        (() => {
          const say = (k, v) => webkit.messageHandlers.log.postMessage(k + ' ' + v);
          for (const k of ['log','warn','error']) { const f = console[k]; console[k] = (...a) => { say(k, a.map(x => x && x.stack ? x + ' ' + x.stack : String(x)).join(' ').slice(0, 1500)); f.apply(console, a); }; }
          addEventListener('error', e => say('ERROR', e.message + ' ' + (e.filename || '') + ':' + e.lineno));
          addEventListener('unhandledrejection', e => say('REJECT', e.reason && (e.reason.stack || e.reason)));
          Object.defineProperty(window, 'devicePixelRatio', {get: () => \(d)});
          const mm = window.matchMedia.bind(window);
          window.matchMedia = q => q.includes('pointer:coarse') ? {matches: true, addEventListener() {}, addListener() {}} : mm(q);
          let was = '';
          setInterval(() => { const l = document.getElementById('load'), k = window.kingsmere, s = (l ? l.textContent : '') + ' | ' + document.body.className + ' | ' + (k ? JSON.stringify(k.times) + ' level ' + k.level + ' done ' + !!k.done + ' bytes ' + ((k.town && k.town.bytes || 0) / 1e6).toFixed(1) : ''); if (s !== was) { was = s; say('page', s); } }, 1000);
        })();
        """
        c.userContentController.addUserScript(WKUserScript(source: js, injectionTime: .atDocumentStart, forMainFrameOnly: false))
        c.userContentController.add(self, name: "log")
        web = WKWebView(frame: NSRect(x: 0, y: 0, width: w, height: h), configuration: c)
        web.customUserAgent = "Mozilla/5.0 (iPhone; CPU iPhone OS 26_1 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.1 Mobile/15E148 Safari/604.1"
        web.navigationDelegate = self
        win = NSWindow(contentRect: NSRect(x: 40, y: 40, width: w, height: h), styleMask: [.titled], backing: .buffered, defer: false)
        win.title = "page test"
        win.contentView = web
        win.orderFrontRegardless()
        web.load(URLRequest(url: URL(string: a[1])!))
        Timer.scheduledTimer(withTimeInterval: 1.0, repeats: true) { _ in self.look() }
        if a.count > 6, let t = try? String(contentsOfFile: a[6], encoding: .utf8) {
            for l in t.split(separator: "\n") {
                let c = l.components(separatedBy: "\t")
                Timer.scheduledTimer(withTimeInterval: Double(c[0])!, repeats: false) { _ in
                    if c[1] == "shot" { self.web.takeSnapshot(with: nil) { im, _ in
                        if let t = im?.tiffRepresentation, let b = NSBitmapImageRep(data: t), let j = b.representation(using: .jpeg, properties: [:]) { try? j.write(to: URL(fileURLWithPath: c[2])) } } }
                    else { self.say("do " + c[1]); self.web.evaluateJavaScript(c[1]) { _, e in if let e = e { self.say("js \(e)") } } }
                }
            }
        }
        Timer.scheduledTimer(withTimeInterval: Double(a[2])!, repeats: false) { _ in
            let s = WKSnapshotConfiguration()
            self.web.takeSnapshot(with: s) { im, _ in
                if let t = im?.tiffRepresentation, let b = NSBitmapImageRep(data: t), let j = b.representation(using: .jpeg, properties: [:]) { try? j.write(to: URL(fileURLWithPath: "shot.jpg")) }
                self.say("peaks " + self.peak.map { "\($0.key) \(Int($0.value)) MB" }.joined(separator: ", "))
                exit(0)
            }
            DispatchQueue.main.asyncAfter(deadline: .now() + 6) { self.say("peaks \(self.peak)"); exit(0) }
        }
    }
    func pid(_ k: String) -> Int32 { (web.value(forKey: k) as? NSNumber)?.int32Value ?? 0 }
    var lastLine = ""
    func look() {
        var line = ""
        for (n, k) in [("content", "_webProcessIdentifier"), ("gpu", "_gpuProcessIdentifier")] {
            let p = pid(k)
            if p <= 0 { continue }
            var u = rusage_info_v4()
            let r = withUnsafeMutablePointer(to: &u) { q in q.withMemoryRebound(to: rusage_info_t?.self, capacity: 1) { proc_pid_rusage(p, RUSAGE_INFO_V4, $0) } }
            if r != 0 { continue }
            let mb = Double(u.ri_phys_footprint) / 1048576, top = Double(u.ri_lifetime_max_phys_footprint) / 1048576
            peak[n] = max(peak[n] ?? 0, top)
            line += "\(n) \(Int(mb)) (max \(Int(top)))  "
        }
        if line != lastLine { lastLine = line; say("mem " + line) }
    }
    func userContentController(_ u: WKUserContentController, didReceive m: WKScriptMessage) { say("\(m.body)") }
    func webViewWebContentProcessDidTerminate(_ w: WKWebView) { say("CONTENT PROCESS ENDED") }
    func webView(_ w: WKWebView, didFail n: WKNavigation!, withError e: Error) { say("fail \(e)") }
    func webView(_ w: WKWebView, didFailProvisionalNavigation n: WKNavigation!, withError e: Error) { say("fail \(e)") }
}
let app = NSApplication.shared, run = Run()
app.setActivationPolicy(.accessory)
app.delegate = run
app.run()
