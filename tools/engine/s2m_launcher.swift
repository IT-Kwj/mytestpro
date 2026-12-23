// (switch2mac) The settings window a game built by Hermit shows before it starts, when it is opened from Finder, the Dock or Spotlight: the same "Ready to play"
// screen as Hermit's own (its Play opens it there and starts the game with DM_LAUNCHER=0, so this window does not show twice). tools/engine/patch.py puts this
// file in place of nxnative's dm/mac/Launcher.swift when the engine's launcher model (dm/ios/Sources/LauncherSettings.swift) has what it reads; an engine without it keeps
// nxnative's own window. Everything else is nxnative's: launch.json's settings, the saved choices (launcher.<VAR> in the app's preferences, which Hermit's sheet
// writes too), launcher.c's handling of 0 / 1 / 2, "hold Option at launch" when the window is switched off. Play (Return) starts the game; the X (Esc, ⌘Q) quits
// without it. The window never takes focus by itself: an app opened in the background (open -g) keeps it behind until the player switches to it
import AppKit
import AVFAudio
import CoreText
import Darwin
import QuartzCore
import SwiftUI

private func info(_ key: String) -> String? { Bundle.main.object(forInfoDictionaryKey: key) as? String }

// Hermit's interface face, Manrope (SIL OFL 1.1, app/fonts), as base64: hermit.py's launcher_window writes the font into this line when it puts the window in
// place, so the game's window is set as Hermit's sheet is. Left empty (this file on its own), the window uses the system face.
let s2mManrope = ""

private enum S2MFont {   // as Hermit's Typography: the variable font at the weight SwiftUI names, each size and weight made once
    private static let face: CTFontDescriptor? = Data(base64Encoded: s2mManrope).flatMap { $0.isEmpty ? nil : CTFontManagerCreateFontDescriptorFromData($0 as CFData) }
    private struct Key: Hashable { let size: CGFloat; let weight: Font.Weight }
    private static var made: [Key: Font] = [:]
    private static func axis(_ w: Font.Weight) -> CGFloat {
        switch w {
        case .ultraLight: return 200
        case .thin, .light: return 300
        case .medium: return 500
        case .semibold: return 600
        case .bold: return 700
        case .heavy, .black: return 800
        default: return 400
        }
    }
    static func f(_ size: CGFloat, _ weight: Font.Weight = .regular) -> Font {
        let key = Key(size: size, weight: weight)
        if let font = made[key] { return font }
        var font = Font.system(size: size, weight: weight)
        if let face {
            let v = CTFontDescriptorCreateCopyWithAttributes(face, [kCTFontVariationAttribute: [0x7767_6874: axis(weight)]] as CFDictionary)
            font = Font(CTFontCreateWithFontDescriptor(v, size, nil))
        }
        made[key] = font
        return font
    }
}

// A switch that sets other settings while it is on (launcher.c's presets): those rows show the value it sets and can't be changed, so the window never says 60 fps
// while frame generation runs the game at 30
private let s2mPresets: [(on: String, sets: [String: String])] = [
    ("DM_FRAMEGEN", ["DM_FPS_TARGET": "30"]),                                // framegen_preset
    ("DM_FAST_720", ["DM_RENDER_SCALE": "0.82", "DM_UPSCALER": "metalfx"]),  // fast_preset
]

private let s2mLanEnabled = info("DMLanUI") == "1"
// Nextendo is opt-in per launch. A stale Info.plist value from an older development bundle cannot bring its tab back.
private let s2mNextendoRuntimeReady = ProcessInfo.processInfo.environment["S2M_LAN_NEXTENDO"] == "1"
    && info("DMNextendoReady") == "1"
private let s2mGameTitleId = UInt64(info("DMTitleID") ?? "", radix: 16) ?? 0
private let s2mGameMatchNames = (info("DMGameMatchNames") ?? "")
    .split(separator: ",").map { $0.trimmingCharacters(in: .whitespaces).lowercased() }

private enum S2MLanMode: String, CaseIterable {
    case lan, publicRoom, direct, nextendo
    static var visibleCases: [Self] {
        allCases.filter { $0 != .nextendo || s2mNextendoRuntimeReady }
    }
    var label: String {
        switch self {
        case .lan: return "局域网"
        case .publicRoom: return "公共房间"
        case .direct: return "直接连接"
        case .nextendo: return "Nextendo"
        }
    }
}

private struct S2MNetworkInterface: Identifiable, Hashable {
    let name: String
    let address: String
    let prefix: Int

    var value: String { "\(address)/\(prefix)" }
    var id: String { "\(name)|\(value)" }
    var label: String { "\(name) · \(value)" }
}

private enum S2MNetwork {
    static func ipv4Interfaces() -> [S2MNetworkInterface] {
        var list: UnsafeMutablePointer<ifaddrs>?
        guard getifaddrs(&list) == 0, let first = list else { return [] }
        defer { freeifaddrs(first) }
        var found: [String: S2MNetworkInterface] = [:]
        var cursor: UnsafeMutablePointer<ifaddrs>? = first
        while let item = cursor {
            let next = item.pointee.ifa_next
            defer { cursor = next }
            guard let addressPtr = item.pointee.ifa_addr,
                  let maskPtr = item.pointee.ifa_netmask,
                  addressPtr.pointee.sa_family == sa_family_t(AF_INET) else { continue }
            let flags = Int32(item.pointee.ifa_flags)
            guard (flags & IFF_UP) != 0,
                  (flags & IFF_RUNNING) != 0,
                  (flags & IFF_LOOPBACK) == 0 else { continue }
            let name = String(cString: item.pointee.ifa_name)
            if ["anpi", "awdl", "gif", "llw", "lo", "stf"].contains(where: { name.hasPrefix($0) }) {
                continue
            }
            let address = UnsafeRawPointer(addressPtr).assumingMemoryBound(to: sockaddr_in.self).pointee
            let mask = UnsafeRawPointer(maskPtr).assumingMemoryBound(to: sockaddr_in.self).pointee
            var rawAddress = address.sin_addr
            var buffer = [CChar](repeating: 0, count: Int(INET_ADDRSTRLEN))
            let ip = buffer.withUnsafeMutableBufferPointer { output -> String? in
                guard let base = output.baseAddress,
                      inet_ntop(AF_INET, &rawAddress, base, socklen_t(output.count)) != nil
                else { return nil }
                return String(cString: base)
            }
            guard let ip, ip != "0.0.0.0" else { continue }
            let maskValue = UInt32(bigEndian: mask.sin_addr.s_addr)
            let prefix = maskValue.nonzeroBitCount
            let entry = S2MNetworkInterface(name: name, address: ip, prefix: prefix)
            found[entry.id] = entry
        }
        func priority(_ entry: S2MNetworkInterface) -> Int {
            if entry.name.hasPrefix("en") { return 0 }
            if entry.name.hasPrefix("utun") { return 1 }
            return 2
        }
        return found.values.sorted {
            let left = priority($0), right = priority($1)
            if left != right { return left < right }
            if $0.name != $1.name { return $0.name < $1.name }
            return $0.address < $1.address
        }
    }
}

private struct S2MRoomPlayer: Decodable {
    let nickname: String?
}

private struct S2MRoom: Decodable, Identifiable {
    let address: String
    let description: String?
    let hasPassword: Bool?
    let maxPlayers: Int?
    let name: String
    let netVersion: Int?
    let players: [S2MRoomPlayer]?
    let port: Int
    let preferredGameId: UInt64?
    let preferredGameName: String?
    var id: String { "\(address):\(port)/\(name)" }
    var matchesGame: Bool {
        if preferredGameId == s2mGameTitleId { return true }
        if preferredGameId == nil || preferredGameId == 0 { return true }
        let game = (preferredGameName ?? "").lowercased()
        return s2mGameMatchNames.contains { game.contains($0) }
    }
}

private struct S2MLobby: Decodable { let rooms: [S2MRoom] }

private final class S2MLanAuthorization: ObservableObject {
    @Published private(set) var state = 0
    @Published private(set) var active = false
    @Published private(set) var busy = false
    @Published private(set) var requestCode = ""
    @Published private(set) var message = "正在检查联机授权…"
    @Published private(set) var deviceID = ""
    @Published private(set) var expiresAt = 0
    @Published private(set) var capabilities: Set<String> = []
    @Published private(set) var modeError = ""
    private var token = ""

    private var api: String { info("DMLanLicenseURL") ?? "https://auth.gamex.de5.net" }
    private var gameID: String { info("DMTitleID") ?? "" }
    private var buildFamily: String { info("DMBuildFamily") ?? "no-lag-kart-1.8.0-lan" }
    private var displayName: String { Host.current().localizedName ?? "Mac" }

    var stateLabel: String {
        switch state {
        case 1: return "等待批准"
        case 2: return "已授权"
        case 3: return "已拒绝"
        case 4: return "已撤销"
        case 5: return "未申请"
        case 6: return "连接错误"
        default: return "检查中"
        }
    }

    var summary: String {
        if !modeError.isEmpty { return modeError }
        if !requestCode.isEmpty && state == 1 {
            return "等待管理员在授权页允许这台 Mac"
        }
        return message
    }

    func allows(_ mode: S2MLanMode) -> Bool {
        guard active else { return false }
        switch mode {
        case .lan: return capabilities.contains("direct-lan")
        case .publicRoom, .direct: return capabilities.contains("eglantine-room-v1")
        case .nextendo: return s2mNextendoRuntimeReady && capabilities.contains("nextendo-v1")
        }
    }

    func showModeError(_ message: String) {
        modeError = message
    }

    func clearModeError() {
        modeError = ""
    }

    func refresh() {
        guard !busy else { return }
        busy = true
        let api = api, game = gameID, build = buildFamily, name = displayName
        DispatchQueue.global(qos: .userInitiated).async {
            let reply = Self.callRefresh(api: api, game: game,
                                         build: build, name: name)
            DispatchQueue.main.async { self.apply(reply, busy: false) }
        }
    }

    func startSession(done: @escaping (Bool) -> Void) {
        guard !busy else { return }
        busy = true
        let api = api, game = gameID, build = buildFamily
        DispatchQueue.global(qos: .userInitiated).async {
            let session = Self.callStart(api: api, game: game, build: build)
            DispatchQueue.main.async {
                self.apply(session, busy: false)
                if session.active, !self.token.isEmpty {
                    done(true)
                } else {
                    done(false)
                }
            }
        }
    }

    func installSession() {
        guard !token.isEmpty else { return }
        token.withCString { value in
            _ = setenv("DM_LAN_SESSION", value, 1)
            _ = setenv("DM_LAN_AUTH_URL", api, 1)
            _ = setenv("DM_GAME_ID", gameID, 1)
            _ = setenv("DM_LAN_BUILD_FAMILY", buildFamily, 1)
        }
    }

    private struct Reply {
        var state = 6
        var active = false
        var message = "授权服务不可用"
        var requestCode = ""
        var deviceID = ""
        var expiresAt = 0
        var token = ""
        var capabilities: Set<String> = []
    }

    private static func parse(_ text: String) -> Reply {
        var reply = Reply()
        guard let data = text.data(using: .utf8),
              let value = try? JSONSerialization.jsonObject(with: data) as? [String: Any]
        else { return reply }
        reply.state = (value["state"] as? NSNumber)?.intValue ?? 6
        reply.active = (value["active"] as? NSNumber)?.boolValue ?? false
        reply.message = value["message"] as? String ?? reply.message
        reply.requestCode = value["request_code"] as? String ?? ""
        reply.deviceID = value["device_id"] as? String ?? ""
        reply.expiresAt = (value["expires_at"] as? NSNumber)?.intValue ?? 0
        reply.token = value["token"] as? String ?? ""
        reply.capabilities = Set(value["capabilities"] as? [String] ?? [])
        return reply
    }

    private static func runHost(_ arguments: [String]) -> Reply {
        let host = Bundle.main.bundleURL
            .appendingPathComponent("Contents/MacOS/dmhost")
        guard FileManager.default.isExecutableFile(atPath: host.path) else {
            return Reply(message: "找不到联机授权组件")
        }
        let process = Process()
        let pipe = Pipe()
        process.executableURL = host
        process.arguments = arguments
        process.standardOutput = pipe
        process.standardError = FileHandle.nullDevice
        do {
            try process.run()
        } catch {
            return Reply(message: "无法启动联机授权组件：\(error.localizedDescription)")
        }
        let data = pipe.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationStatus == 0,
              let text = String(data: data, encoding: .utf8)
        else {
            return Reply(message: "联机授权组件没有返回有效结果")
        }
        return parse(text)
    }

    private static func callRefresh(api: String, game: String,
                                    build: String, name: String) -> Reply {
        runHost(["--lan-auth-refresh", api, game, build, name])
    }

    private static func callStart(api: String, game: String, build: String) -> Reply {
        runHost(["--lan-auth-start", api, game, build])
    }

    private func apply(_ reply: Reply, busy: Bool) {
        state = reply.state
        active = reply.active
        message = reply.message
        if !reply.requestCode.isEmpty { requestCode = reply.requestCode }
        deviceID = reply.deviceID
        expiresAt = reply.expiresAt
        capabilities = reply.capabilities
        if !reply.token.isEmpty { token = reply.token }
        self.busy = busy
    }
}

private final class S2MNextendoAccount: ObservableObject {
    @Published private(set) var state = 0
    @Published private(set) var active = false
    @Published private(set) var busy = false
    @Published private(set) var username = ""
    @Published private(set) var friendCode = ""
    @Published private(set) var message = "正在检查 Nextendo…"
    @Published private(set) var ready = false
    private var nexToken = ""
    private var serverHost = ""
    private var serverIP = ""
    private var natHost = ""
    private var natIP = ""
    private var caFile = ""
    private var nextendoPID = ""
    private var nextendoAccount = ""
    private var overlayPath = ""

    private var api: String { info("DMNextendoOrigin") ?? "https://nextendo.network" }
    private var clientID: String { info("DMNextendoClientID") ?? "" }
    private var titleID: String { info("DMTitleID") ?? "" }
    var configured: Bool { clientID.hasPrefix("nxc_") && !titleID.isEmpty }

    private var applicationRoot: URL {
        if let value = ProcessInfo.processInfo.environment["DM_ROOT"], !value.isEmpty {
            return URL(fileURLWithPath: value, isDirectory: true)
        }
        return FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent("Library/Application Support/nxnative/\(titleID)", isDirectory: true)
    }

    private func prepareOverlay() -> URL {
        let overlay = applicationRoot.appendingPathComponent("overlay", isDirectory: true)
        try? FileManager.default.createDirectory(at: overlay, withIntermediateDirectories: true)
        let config = overlay.appendingPathComponent("npln_config.json")
        if !FileManager.default.fileExists(atPath: config.path) {
            try? "{}\n".write(to: config, atomically: true, encoding: .utf8)
        }
        return overlay
    }

    private func resolvedIPv4(_ host: String) -> String {
        guard !host.isEmpty else { return host }
        var hints = addrinfo(
            ai_flags: 0, ai_family: AF_INET, ai_socktype: SOCK_STREAM,
            ai_protocol: 0, ai_addrlen: 0, ai_canonname: nil,
            ai_addr: nil, ai_next: nil)
        var result: UnsafeMutablePointer<addrinfo>?
        guard host.withCString({ getaddrinfo($0, nil, &hints, &result) }) == 0,
              let first = result else { return host }
        defer { freeaddrinfo(result) }
        var text = [CChar](repeating: 0, count: Int(NI_MAXHOST))
        guard getnameinfo(first.pointee.ai_addr, first.pointee.ai_addrlen,
                          &text, socklen_t(text.count), nil, 0,
                          NI_NUMERICHOST) == 0 else { return host }
        return String(cString: text)
    }

    var stateLabel: String {
        if !configured { return "未配置" }
        switch state {
        case 1: return "未登录"
        case 2: return "登录中"
        case 3: return ready ? "会话就绪" : "已登录"
        case 4: return "连接错误"
        case 5: return "无法检查"
        default: return "检查中"
        }
    }

    var summary: String {
        if !configured { return "当前构建尚未配置 Nextendo 客户端 ID" }
        return message
    }

    var hasCachedLogin: Bool { !username.isEmpty }

    func refresh() {
        guard !busy, configured else {
            if !configured {
                state = 0
                active = false
                message = "当前构建尚未配置 Nextendo 客户端 ID"
            }
            return
        }
        busy = true
        state = 0
        message = hasCachedLogin ? "正在确认上次登录…" : "正在检查 Nextendo…"
        let api = api, client = clientID, title = titleID
        DispatchQueue.global(qos: .userInitiated).async {
            let reply = Self.runHost(["--nextendo-status", api, client, title])
            DispatchQueue.main.async { self.apply(reply, busy: false) }
        }
    }

    func signIn() {
        guard !busy, configured else { refresh(); return }
        busy = true
        state = 2
        message = "请在浏览器中完成 Nextendo 登录"
        let api = api, client = clientID, title = titleID
        DispatchQueue.global(qos: .userInitiated).async {
            let reply = Self.runHost(["--nextendo-login", api, client, title])
            DispatchQueue.main.async { self.apply(reply, busy: false) }
        }
    }

    func signOut() {
        guard !busy, configured else { return }
        busy = true
        let api = api, client = clientID, title = titleID
        DispatchQueue.global(qos: .userInitiated).async {
            let reply = Self.runHost(["--nextendo-logout", api, client, title])
            DispatchQueue.main.async { self.apply(reply, busy: false) }
        }
    }

    func prepare(done: @escaping (Bool) -> Void) {
        guard configured, active, !busy else { done(false); return }
        busy = true
        let api = api, client = clientID, title = titleID
        let root = applicationRoot
        let overlay = prepareOverlay()
        DispatchQueue.global(qos: .userInitiated).async {
            let reply = Self.runHost(["--nextendo-prepare", api, client, title, root.path])
            DispatchQueue.main.async {
                self.apply(reply, busy: false)
                if reply.state == "ready" { self.overlayPath = overlay.path }
                done(reply.state == "ready" && self.active)
            }
        }
    }

    func installEnvironment() {
        guard ready, !nexToken.isEmpty, !serverHost.isEmpty, !natHost.isEmpty,
              !caFile.isEmpty else { return }
        let overlay = prepareOverlay()
        overlayPath = overlay.path
        let certificate = overlay.appendingPathComponent("nextendo-ca.pem")
        let source = URL(fileURLWithPath: caFile)
        try? FileManager.default.removeItem(at: certificate)
        try? FileManager.default.copyItem(at: source, to: certificate)
        setenv("DM_ROMFS_OVERLAY", overlay.path, 1)
        setenv("DM_GAME_ENV",
               "GRPC_NOT_USE_SYSTEM_SSL_ROOTS=1 GRPC_DEFAULT_SSL_ROOTS_FILE_PATH=_npln:/nextendo-ca.pem", 1)
        setenv("DM_NEXTENDO_NPLN_DELAY_MS", "0", 1)
        setenv("DM_NEXTENDO", "1", 1)
        setenv("DM_LAN_MODE", S2MLanMode.nextendo.rawValue, 1)
        nexToken.withCString { value in
            _ = setenv("DM_NEXTENDO_NEX_TOKEN", value, 1)
        }
        let serverAddress = serverIP.isEmpty ? resolvedIPv4(serverHost) : serverIP
        serverAddress.withCString {
            _ = setenv("DM_NEXTENDO_SERVER_HOST", $0, 1)
        }
        let natAddress = natIP.isEmpty ? resolvedIPv4(natHost) : natIP
        natAddress.withCString {
            _ = setenv("DM_NEXTENDO_NAT_HOST", $0, 1)
        }
        caFile.withCString { value in
            _ = setenv("DM_NEXTENDO_CA_FILE", value, 1)
        }
        username.withCString { value in
            _ = setenv("DM_NEXTENDO_USERNAME", value, 1)
        }
        nextendoPID.withCString { value in
            _ = setenv("DM_NEXTENDO_PID", value, 1)
        }
        nextendoAccount.withCString { value in
            _ = setenv("DM_NEXTENDO_ACCOUNT_ID", value, 1)
        }
        setenv("DM_NEXTENDO_GAME_VERSION",
               (info("CFBundleShortVersionString") ?? "1.8.0").cString(using: .utf8), 1)
    }

    private struct Reply {
        var state: String = "error"
        var active = false
        var message = "Nextendo 请求失败"
        var username = ""
        var friendCode = ""
        var nexToken = ""
        var serverHost = ""
        var serverIP = ""
        var natHost = ""
        var natIP = ""
        var caFile = ""
        var pid = ""
        var account = ""
    }

    private static func parse(_ text: String) -> Reply {
        var reply = Reply()
        guard let data = text.data(using: .utf8),
              let value = try? JSONSerialization.jsonObject(with: data) as? [String: Any]
        else { return reply }
        reply.state = value["state"] as? String ?? "error"
        reply.active = (value["active"] as? NSNumber)?.boolValue ?? false
        reply.message = value["message"] as? String ?? reply.message
        reply.username = value["username"] as? String ?? ""
        reply.friendCode = value["friend_code"] as? String ?? ""
        reply.nexToken = value["nex_token"] as? String ?? ""
        reply.serverHost = value["server_host"] as? String ?? ""
        reply.serverIP = value["server_ip"] as? String ?? ""
        reply.natHost = value["nat_host"] as? String ?? ""
        reply.natIP = value["nat_ip"] as? String ?? ""
        reply.caFile = value["ca_file"] as? String ?? ""
        reply.pid = (value["pid"] as? NSNumber)?.stringValue ?? ""
        reply.account = value["account"] as? String ?? ""
        return reply
    }

    private static func runHost(_ arguments: [String]) -> Reply {
        let host = Bundle.main.bundleURL
            .appendingPathComponent("Contents/MacOS/dmhost")
        guard FileManager.default.isExecutableFile(atPath: host.path) else {
            return Reply(message: "找不到 Nextendo 登录组件")
        }
        let process = Process()
        let pipe = Pipe()
        process.executableURL = host
        process.arguments = arguments
        process.standardOutput = pipe
        process.standardError = FileHandle.nullDevice
        do {
            try process.run()
        } catch {
            return Reply(message: "无法启动 Nextendo 登录：\(error.localizedDescription)")
        }
        let data = pipe.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationStatus == 0,
              let text = String(data: data, encoding: .utf8)
        else {
            return Reply(message: "Nextendo 登录组件没有返回有效结果")
        }
        return parse(text)
    }

    private func apply(_ reply: Reply, busy: Bool) {
        if reply.state == "error" {
            // Keep the last known identity when the network is temporarily
            // unavailable, but do not claim that online play is ready.
            active = false
            ready = false
            state = 5
            message = reply.message
            self.busy = busy
            return
        }

        if reply.state == "unlinked" {
            active = false
            ready = false
            state = 1
            username = ""
            friendCode = ""
            message = reply.message
            nexToken = ""
            serverHost = ""
            serverIP = ""
            natHost = ""
            natIP = ""
            caFile = ""
            nextendoPID = ""
            nextendoAccount = ""
            self.busy = busy
            return
        }

        if reply.state == "refused" {
            active = false
            ready = false
            state = 4
            message = reply.message
            self.busy = busy
            return
        }

        active = reply.active
        username = reply.username
        friendCode = reply.friendCode
        message = reply.message
        ready = reply.state == "ready"
        if ready {
            state = 3
            nexToken = reply.nexToken
            serverHost = reply.serverHost
            serverIP = reply.serverIP
            natHost = reply.natHost
            natIP = reply.natIP
            caFile = reply.caFile
            nextendoPID = reply.pid
            nextendoAccount = reply.account
        } else {
            state = 3
            nexToken = ""
            serverHost = ""
            serverIP = ""
            natHost = ""
            natIP = ""
            caFile = ""
            nextendoPID = ""
            nextendoAccount = ""
        }
        self.busy = busy
    }
}

private final class S2MLanSettings: ObservableObject {
    @Published var mode: S2MLanMode { didSet { save() } }
    @Published var nickname: String { didSet { save() } }
    @Published var localIP: String { didSet { save() } }
    @Published var host: String { didSet { save() } }
    @Published var port: String { didSet { save() } }
    @Published var password: String { didSet { save() } }
    @Published var lobbyURL: String { didSet { save() } }
    @Published var selectedHost: String { didSet { save() } }
    @Published var selectedPort: String { didSet { save() } }
    @Published var selectedName: String { didSet { save() } }

    private let defaults = UserDefaults.standard

    init() {
        let saved = S2MLanMode(rawValue: defaults.string(forKey: "lan.mode") ?? "") ?? .lan
        mode = saved == .nextendo && !s2mNextendoRuntimeReady ? .lan : saved
        nickname = defaults.string(forKey: "lan.nickname") ?? "IT_K"
        localIP = defaults.string(forKey: "lan.ip") ?? ""
        host = defaults.string(forKey: "lan.host") ?? ""
        port = defaults.string(forKey: "lan.port") ?? "24872"
        password = defaults.string(forKey: "lan.password") ?? ""
        lobbyURL = defaults.string(forKey: "lan.lobby") ?? info("DMLobbyURL") ?? "https://api.ynet-fun.xyz/lobby"
        selectedHost = defaults.string(forKey: "lan.selectedHost") ?? ""
        selectedPort = defaults.string(forKey: "lan.selectedPort") ?? "24872"
        selectedName = defaults.string(forKey: "lan.selectedName") ?? ""
        save()
    }

    var choiceHost: String { mode == .direct ? host : selectedHost }
    var choicePort: String { mode == .direct ? port : selectedPort }
    var signature: String {
        "\(mode.rawValue)|\(choiceHost)|\(choicePort)|\(password)|\(nickname)|\(localIP)"
    }

    func choose(_ room: S2MRoom) {
        selectedHost = room.address
        selectedPort = String(room.port)
        selectedName = room.name
        if mode == .publicRoom { save() }
    }

    func save() {
        defaults.set(mode.rawValue, forKey: "lan.mode")
        defaults.set(nickname, forKey: "lan.nickname")
        defaults.set(localIP, forKey: "lan.ip")
        defaults.set(host, forKey: "lan.host")
        defaults.set(port, forKey: "lan.port")
        defaults.set(password, forKey: "lan.password")
        defaults.set(lobbyURL, forKey: "lan.lobby")
        defaults.set(selectedHost, forKey: "lan.selectedHost")
        defaults.set(selectedPort, forKey: "lan.selectedPort")
        defaults.set(selectedName, forKey: "lan.selectedName")
        if mode == .nextendo {
            write(mode: "nextendo", nickname: nickname.isEmpty ? "IT_K" : nickname)
            return
        }
        let safeNickname = nickname.isEmpty ? "IT_K" : nickname
        if mode == .lan || choiceHost.isEmpty {
            write(mode: "lan", nickname: safeNickname, localIP: localIP)
            return
        }
        write(mode: "eglantine", host: choiceHost, port: choicePort,
              password: password, nickname: safeNickname)
    }

    private func write(mode: String, host: String = "", port: String = "24872",
                       password: String = "", nickname: String = "IT_K",
                       localIP: String = "") {
        let root: URL
        if let value = ProcessInfo.processInfo.environment["DM_ROOT"], !value.isEmpty {
            root = URL(fileURLWithPath: value, isDirectory: true)
        } else {
            let id = info("DMTitleID") ?? ""
            root = FileManager.default.homeDirectoryForCurrentUser
                .appendingPathComponent("Library/Application Support/nxnative/\(id)", isDirectory: true)
        }
        try? FileManager.default.createDirectory(at: root, withIntermediateDirectories: true, attributes: nil)
        func line(_ key: String, _ value: String) -> String {
            key + "=" + value.replacingOccurrences(of: "\n", with: " ")
                .replacingOccurrences(of: "\r", with: " ")
        }
        var lines = [
            line("mode", mode),
            line("host", host),
            line("port", port),
            line("password", password),
            line("nickname", nickname),
        ]
        if mode == "lan" {
            lines.append(line("ip", localIP))
        }
        let text = lines.joined(separator: "\n") + "\n"
        try? text.write(to: root.appendingPathComponent("lan-room.env"), atomically: true, encoding: .utf8)
    }
}

private enum S2M {   // Hermit's colours (app/Sources/NXLauncher/LauncherPalette.swift)
    static let background = Color(red: 0.055, green: 0.055, blue: 0.06)
    static let surface = Color(red: 0.10, green: 0.10, blue: 0.11)
    static let green = Color(red: 0.25, green: 0.84, blue: 0.47)
    static let red = Color(red: 0.92, green: 0.27, blue: 0.27)
    static let off = Color(red: 0.86, green: 0.24, blue: 0.24)
    static let controlWidth: CGFloat = 230
}

private struct S2MSwitch: ToggleStyle {   // Hermit's switch: green on, red off, a dark knob
    @Environment(\.isEnabled) private var enabled
    func makeBody(configuration: Configuration) -> some View {
        Button { withAnimation(.spring(response: 0.25, dampingFraction: 0.8)) { configuration.isOn.toggle() } } label: {
            ZStack(alignment: configuration.isOn ? .trailing : .leading) {
                Capsule().fill(configuration.isOn ? S2M.green : S2M.off)
                Circle().fill(S2M.background).padding(3).shadow(color: .black.opacity(0.3), radius: 2, y: 1)
            }
            .frame(width: 40, height: 24).contentShape(Capsule())
        }
        .buttonStyle(.plain).opacity(enabled ? 1 : 0.45)
    }
}

private struct S2MSegmented: View {   // a choice of a few short options: one pill each, the chosen one green
    let options: [[String]]
    let selection: String
    var disabled: Set<String> = []
    let pick: (String) -> Void
    var body: some View {
        HStack(spacing: 0) {
            ForEach(options, id: \.self) { o in
                let on = o[0] == selection
                let off = disabled.contains(o[0])
                Button { pick(o[0]) } label: {
                    Text(o.count > 1 ? o[1] : o[0]).font(S2MFont.f(13, .semibold)).lineLimit(1).minimumScaleFactor(0.8)
                        .foregroundStyle(on ? Color.black : Color.primary)
                        .frame(maxWidth: .infinity).padding(.vertical, 7)
                        .background(on ? S2M.green : Color.clear, in: Capsule()).contentShape(Capsule())
                }
                .buttonStyle(.plain)
                .disabled(off)
                .opacity(off ? 0.35 : 1)
            }
        }
        .padding(3).background(Color.white.opacity(0.06), in: Capsule()).overlay(Capsule().strokeBorder(Color.white.opacity(0.08)))
    }
}

private struct S2MDropdown: View {   // a longer choice: a pill with the current option and a chevron, a menu of the rest
    let options: [[String]]
    let selection: String
    let pick: (String) -> Void
    var body: some View {
        let current = options.first { $0[0] == selection }.map { $0.count > 1 ? $0[1] : $0[0] } ?? selection
        Menu {
            ForEach(options, id: \.self) { o in Button(o.count > 1 ? o[1] : o[0]) { pick(o[0]) } }
        } label: {
            HStack {
                Text(current).font(S2MFont.f(13, .semibold)).lineLimit(1)
                Spacer(minLength: 6)
                Image(systemName: "chevron.down").font(.system(size: 10, weight: .bold)).foregroundStyle(.secondary)
            }
            .padding(.horizontal, 16).padding(.vertical, 9)
            .background(Color.white.opacity(0.06), in: Capsule()).overlay(Capsule().strokeBorder(Color.white.opacity(0.08)))
            .contentShape(Capsule())
        }
        .menuStyle(.button).buttonStyle(.plain).menuIndicator(.hidden)
    }
}

private func s2mSectionName(_ s: String) -> String {   // the same headings as the in-game key-2 panel
    switch s {
    case "Game": return "显示"
    case "Controls": return "控制"
    case "Performance": return "性能"
    default: return s
    }
}

struct LauncherView: View {
    @ObservedObject var m: LauncherModel
    let done: (Bool) -> Void
    let fit: (CGFloat) -> Void
    @AppStorage("window.show") private var show = true
    @AppStorage("window.advanced") private var advanced = false
    @StateObject private var authorization = S2MLanAuthorization()
    @StateObject private var lanSettings = S2MLanSettings()
    @StateObject private var nextendo = S2MNextendoAccount()

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            // the header in one compact row: the game's icon, the title and the game's name, the X (quit without the game; Esc and ⌘Q too) on the right;
            // the note under it. No row of its own for the X, so nothing above the title but the window's margin
            HStack(alignment: .center, spacing: 14) {
                Image(nsImage: NSApp.applicationIconImage).resizable().interpolation(.high).aspectRatio(contentMode: .fit)
                    .frame(width: 48, height: 48)
                    .clipShape(RoundedRectangle(cornerRadius: 11, style: .continuous))
                    .accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 2) {
                    Text("准备开玩").font(S2MFont.f(24, .heavy)).tracking(-0.5).lineLimit(1)
                    Text(info("CFBundleName") ?? "游戏").font(S2MFont.f(14)).foregroundStyle(.secondary).lineLimit(1).truncationMode(.tail)
                }
                Spacer(minLength: 8)
                Button { done(false) } label: {
                    Image(systemName: "xmark").font(.system(size: 12, weight: .bold)).foregroundStyle(.secondary)
                        .frame(width: 30, height: 30).background(Color.white.opacity(0.08), in: Circle()).contentShape(Circle())
                }
                .buttonStyle(.plain).keyboardShortcut(.cancelAction).accessibilityLabel("退出")
            }
            .padding(.horizontal, 30).padding(.top, 24)
            Text("启动前检查游戏设置。进入游戏后可按 2 键修改。")
                .font(S2MFont.f(12.5)).foregroundStyle(.tertiary).fixedSize(horizontal: false, vertical: true)
                .padding(.horizontal, 30).padding(.top, 12).padding(.bottom, 18)
            ScrollView {
                VStack(alignment: .leading, spacing: 24) {
                    sections(basic: true)
                    if s2mLanEnabled {
                        S2MLanAuthorizationCard(authorization: authorization)
                        S2MLanRoomCard(settings: lanSettings,
                                       authorization: authorization,
                                       nextendo: nextendo)
                    }
                    if !m.sections(basic: false).isEmpty {
                        card {
                            Button { withAnimation(.easeInOut(duration: 0.18)) { advanced.toggle() } } label: {
                                HStack(spacing: 8) {
                                    Text("高级设置").font(S2MFont.f(14, .medium))
                                    Image(systemName: "chevron.right").font(.system(size: 10, weight: .bold)).foregroundStyle(.secondary)
                                        .rotationEffect(.degrees(advanced ? 90 : 0))
                                    Spacer()
                                    Text("\(m.settings.filter { !$0.basic }.count)").font(S2MFont.f(12)).foregroundStyle(.secondary)
                                }
                                .padding(.horizontal, 18).frame(minHeight: 52).contentShape(Rectangle())
                            }
                            .buttonStyle(.plain)
                        }
                        if advanced { sections(basic: false) }
                    }
                    CloudSavesCard()
                }
                .padding(.horizontal, 30).padding(.bottom, 24)
            }
            Divider().opacity(0.3)
            HStack(spacing: 14) {
                Toggle("", isOn: $show).toggleStyle(S2MSwitch()).labelsHidden()
                Text(show ? "启动前显示" : "启动前显示（启动时按住 Option 键可再次显示）")
                    .font(S2MFont.f(12)).foregroundStyle(.secondary).lineLimit(2)
                Spacer(minLength: 8)
                if m.changed {
                    Button { m.reset() } label: {
                        Text("恢复测试默认值").font(S2MFont.f(13, .semibold)).lineLimit(1).fixedSize()
                            .padding(.horizontal, 16).padding(.vertical, 9)
                            .background(Color.white.opacity(0.06), in: Capsule()).overlay(Capsule().strokeBorder(Color.white.opacity(0.1)))
                    }
                    .buttonStyle(.plain)
                }
                Button { startGame() } label: {   // Play: red, as Hermit's Play
                    HStack(spacing: 7) {
                        Image(systemName: authorization.busy && s2mLanEnabled
                            ? "hourglass" : "play.fill")
                            .font(.system(size: 12, weight: .bold))
                        Text(authorization.busy && s2mLanEnabled ? "正在验证…" :
                                lanSettings.mode == .nextendo && nextendo.busy ? "正在检查…" :
                                lanSettings.mode == .nextendo && !s2mNextendoRuntimeReady ? "传输层开发中" :
                                "开始游戏")
                            .font(S2MFont.f(13.5, .bold))
                    }
                    .lineLimit(1).fixedSize()
                    .foregroundStyle(.black).padding(.horizontal, 26).padding(.vertical, 9)
                    .background(S2M.red, in: Capsule())
                }
                .buttonStyle(.plain).keyboardShortcut(.defaultAction)
                .disabled(s2mLanEnabled &&
                    (authorization.busy || nextendo.busy ||
                     !authorization.allows(lanSettings.mode) ||
                     (lanSettings.mode == .nextendo &&
                      (!s2mNextendoRuntimeReady || !nextendo.active))))
                .opacity(s2mLanEnabled && !authorization.allows(lanSettings.mode)
                    ? 0.45 : 1)
            }
            .padding(.horizontal, 30).padding(.vertical, 16)
        }
        .frame(minWidth: 560, idealWidth: 600, minHeight: 480)
        .ignoresSafeArea(.container, edges: .top)
        .background(S2M.background)
        .tint(S2M.green)
        .preferredColorScheme(.dark)
        .onAppear {
            if s2mLanEnabled && authorization.state == 0 { authorization.refresh() }
            if s2mLanEnabled && nextendo.configured && nextendo.state == 0 && !nextendo.busy {
                nextendo.refresh()
            }
        }
    }

    private func startGame() {
        guard s2mLanEnabled else {
            done(true)
            return
        }
        guard authorization.allows(lanSettings.mode) else {
            authorization.showModeError("当前联机模式没有获得授权")
            return
        }
        if lanSettings.mode == .nextendo {
            guard s2mNextendoRuntimeReady else {
                authorization.showModeError("Nextendo 游戏传输层仍在开发中")
                return
            }
            guard nextendo.active else {
                authorization.showModeError("请先登录 Nextendo")
                return
            }
        }
        authorization.startSession { allowed in
            guard allowed else { return }
            guard authorization.allows(lanSettings.mode) else {
                authorization.showModeError("当前联机模式没有获得授权")
                return
            }
            if lanSettings.mode == .nextendo {
                nextendo.prepare { ready in
                    guard ready else {
                        authorization.showModeError(nextendo.summary)
                        return
                    }
                    authorization.installSession()
                    nextendo.installEnvironment()
                    done(true)
                }
                return
            }
            authorization.installSession()
            done(true)
        }
    }

    @ViewBuilder private func sections(basic: Bool) -> some View {
        ForEach(m.sections(basic: basic), id: \.self) { section in
            let rows = m.rows(in: section, basic: basic)
            if !rows.isEmpty {
                VStack(alignment: .leading, spacing: 10) {
                    Text(s2mSectionName(section)).font(S2MFont.f(15, .semibold)).foregroundStyle(.secondary).padding(.leading, 2)
                    card {
                        ForEach(Array(rows.enumerated()), id: \.element.id) { i, s in
                            if i > 0 { Divider().opacity(0.25).padding(.leading, 18) }
                            row(s)
                        }
                    }
                }
            }
        }
    }

    private func card<Content: View>(@ViewBuilder _ content: () -> Content) -> some View {
        VStack(spacing: 0, content: content)
            .background(S2M.surface.opacity(0.75), in: RoundedRectangle(cornerRadius: 14))
            .overlay(RoundedRectangle(cornerRadius: 14).strokeBorder(Color.white.opacity(0.06)))
    }

    /// The value a preset that is on sets for this row, and the preset's name ("Frame generation"), or nil.
    private func preset(_ env: String) -> (value: String, by: String)? {
        for p in s2mPresets {
            guard let v = p.sets[env], let s = m.settings.first(where: { $0.env == p.on }), (m.values[p.on] ?? s.def) == s.onValue else { continue }
            return (v, s.label.components(separatedBy: " (").first ?? s.label)
        }
        return nil
    }

    @ViewBuilder private func row(_ s: Setting) -> some View {
        let set = preset(s.env)
        let value = set?.value ?? m.values[s.env] ?? s.def
        let fixed = m.fixed.contains(s.env) || set != nil
        HStack(alignment: .center, spacing: 16) {
            VStack(alignment: .leading, spacing: 3) {
                Text(s.label).font(S2MFont.f(14, .medium))
                if s.kind == "range" {
                    Text(m.rangeLabel(s, Double(value) ?? 1)).font(S2MFont.f(12)).foregroundStyle(.secondary)
                } else if !s.note.isEmpty {
                    Text(s.note).font(S2MFont.f(12)).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                }
                if let set { Text("开启时由“\(set.by)”设定").font(S2MFont.f(11.5)).foregroundStyle(.tertiary) }
                else if fixed { Text("由启动设置固定，无法在此更改").font(S2MFont.f(11.5)).foregroundStyle(.tertiary) }
            }
            Spacer(minLength: 12)
            control(s, value).frame(width: S2M.controlWidth, alignment: .trailing).disabled(fixed)
        }
        .padding(.horizontal, 18).padding(.vertical, 13).frame(minHeight: 52)
    }

    @ViewBuilder private func control(_ s: Setting, _ value: String) -> some View {
        switch s.kind {
        case "choice":
            let options = s.options ?? []
            let short = options.count <= 3 && options.allSatisfy { ($0.count > 1 ? $0[1] : $0[0]).count <= 12 }
            if short { S2MSegmented(options: options, selection: value) { m.values[s.env] = $0 } }
            else { S2MDropdown(options: options, selection: value) { m.values[s.env] = $0 } }
        case "range":
            let lo = s.min ?? 0, hi = max(s.max ?? 1, lo + 0.0001)
            Slider(value: Binding(get: { Double(value) ?? lo }, set: { m.values[s.env] = String(format: "%.2f", $0) }), in: lo...hi, step: s.step ?? 0.05)
        default:
            Toggle("", isOn: Binding(get: { value == s.onValue }, set: { m.values[s.env] = $0 ? s.onValue : s.offValue })).toggleStyle(S2MSwitch()).labelsHidden()
        }
    }
}

private struct S2MLanAuthorizationCard: View {
    @ObservedObject var authorization: S2MLanAuthorization

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 10) {
                Image(systemName: authorization.active
                    ? "checkmark.shield.fill" : "shield.lefthalf.filled")
                    .font(.system(size: 14, weight: .semibold))
                    .foregroundStyle(authorization.active ? S2M.green :
                        authorization.state == 6 ? S2M.red : Color.orange)
                Text("联机授权").font(S2MFont.f(14, .medium))
                Spacer()
                Text(authorization.stateLabel)
                    .font(S2MFont.f(12, .semibold))
                    .foregroundStyle(authorization.active ? S2M.green : .secondary)
                Button { authorization.refresh() } label: {
                    Image(systemName: authorization.busy
                        ? "hourglass" : "arrow.clockwise")
                        .font(.system(size: 12, weight: .semibold))
                        .frame(width: 30, height: 28)
                        .background(Color.white.opacity(0.06), in: Circle())
                }
                .buttonStyle(.plain)
                .disabled(authorization.busy)
                .help("刷新授权状态")
            }
            Text(authorization.summary)
                .font(S2MFont.f(12))
                .foregroundStyle(authorization.state == 6 ? S2M.red : .secondary)
                .fixedSize(horizontal: false, vertical: true)
            HStack(spacing: 9) {
                Text("申请码")
                    .font(S2MFont.f(12)).foregroundStyle(.secondary)
                Text(authorization.requestCode.isEmpty ? "--" :
                        authorization.requestCode)
                    .font(.system(size: 15, weight: .bold, design: .monospaced))
                    .textSelection(.enabled)
                Spacer(minLength: 8)
                Button {
                    NSPasteboard.general.clearContents()
                    NSPasteboard.general.setString(authorization.requestCode,
                                                   forType: .string)
                } label: {
                    Image(systemName: "doc.on.doc")
                        .font(.system(size: 11, weight: .semibold))
                        .frame(width: 28, height: 26)
                        .background(Color.white.opacity(0.06), in: Circle())
                }
                .buttonStyle(.plain)
                .disabled(authorization.requestCode.isEmpty)
                .help("复制申请码")
            }
            if authorization.state == 1 || authorization.state == 5 {
                HStack {
                    Spacer(minLength: 8)
                    Button("申请联机授权") { authorization.refresh() }
                        .buttonStyle(.plain)
                        .font(S2MFont.f(12, .semibold))
                        .padding(.horizontal, 12).padding(.vertical, 7)
                        .background(S2M.green.opacity(0.18), in: Capsule())
                        .disabled(authorization.busy)
                }
            }
        }
        .padding(.horizontal, 18).padding(.vertical, 16)
        .background(S2M.surface.opacity(0.75), in: RoundedRectangle(cornerRadius: 14))
        .overlay(RoundedRectangle(cornerRadius: 14).strokeBorder(Color.white.opacity(0.06)))
    }

}

private struct S2MLanRoomCard: View {
    @ObservedObject var settings: S2MLanSettings
    @ObservedObject var authorization: S2MLanAuthorization
    @ObservedObject var nextendo: S2MNextendoAccount
    @State private var rooms: [S2MRoom] = []
    @State private var loading = false
    @State private var loaded = false
    @State private var error = ""
    @State private var probing = false
    @State private var probeSignature = ""
    @State private var probeOK = false
    @State private var probeMessage = ""
    @State private var networkInterfaces: [S2MNetworkInterface] = []

    private typealias ProbeFn = @convention(c) (
        UnsafePointer<CChar>?, UInt32,
        UnsafePointer<CChar>?, UnsafePointer<CChar>?, UnsafePointer<CChar>?,
        UnsafeMutablePointer<Int32>?, UnsafeMutablePointer<CChar>?, UInt
    ) -> Int32
    private static let probe: ProbeFn? = {
        guard let symbol = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "dm_launcher_probe_eglantine")
        else { return nil }
        return unsafeBitCast(symbol, to: ProbeFn.self)
    }()

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            HStack(spacing: 10) {
                Image(systemName: "network").font(.system(size: 14, weight: .semibold))
                    .foregroundStyle(S2M.green)
                Text("联机房间").font(S2MFont.f(14, .medium))
                Spacer()
                Text(status).font(S2MFont.f(12)).foregroundStyle(.secondary).lineLimit(1)
                if settings.mode == .publicRoom {
                    Button { refresh() } label: {
                        Image(systemName: "arrow.clockwise").font(.system(size: 12, weight: .semibold))
                            .frame(width: 30, height: 28)
                            .background(Color.white.opacity(0.06), in: Circle())
                    }
                    .buttonStyle(.plain)
                    .disabled(loading)
                    .help("刷新公共房间")
                }
                if settings.mode == .publicRoom || settings.mode == .direct {
                    Button { probeRoom() } label: {
                        Image(systemName: probing ? "hourglass" : "antenna.radiowaves.left.and.right")
                            .font(.system(size: 12, weight: .semibold))
                            .frame(width: 30, height: 28)
                            .background(Color.white.opacity(0.06), in: Circle())
                    }
                    .buttonStyle(.plain)
                    .disabled(probing || settings.choiceHost.isEmpty || Self.probe == nil)
                    .help("测试当前房间")
                }
            }

            S2MSegmented(
                options: S2MLanMode.visibleCases.map { [$0.rawValue, $0.label] },
                selection: settings.mode.rawValue,
                disabled: Set(S2MLanMode.visibleCases
                    .filter { !authorization.allows($0) }
                    .map(\.rawValue))
            ) { value in
                let mode = S2MLanMode(rawValue: value) ?? .lan
                guard authorization.allows(mode) else {
                    authorization.showModeError("当前联机模式没有获得授权")
                    return
                }
                authorization.clearModeError()
                settings.mode = mode
                if settings.mode == .publicRoom && !loaded { refresh() }
            }

            if settings.mode == .lan {
                Text("同一局域网中的 Mac 直接加入，不经过公共房间服务。")
                    .font(S2MFont.f(12)).foregroundStyle(.secondary)
                HStack(spacing: 10) {
                    Text("本机网络").font(S2MFont.f(12.5)).foregroundStyle(.secondary)
                        .frame(width: 68, alignment: .leading)
                    Picker("本机网络", selection: $settings.localIP) {
                        Text("自动（默认网卡）").tag("")
                        if !settings.localIP.isEmpty &&
                            !networkInterfaces.contains(where: { $0.value == settings.localIP }) {
                            Text("已保存 · \(settings.localIP)").tag(settings.localIP)
                        }
                        ForEach(networkInterfaces) { item in
                            Text(item.label).tag(item.value)
                        }
                    }
                    .labelsHidden()
                    .pickerStyle(.menu)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.horizontal, 6).padding(.vertical, 3)
                    .background(Color.black.opacity(0.18), in: RoundedRectangle(cornerRadius: 7))
                    .overlay(RoundedRectangle(cornerRadius: 7).strokeBorder(Color.white.opacity(0.08)))
                    Button { networkInterfaces = S2MNetwork.ipv4Interfaces() } label: {
                        Image(systemName: "arrow.clockwise").font(.system(size: 12, weight: .semibold))
                            .frame(width: 30, height: 28)
                            .background(Color.white.opacity(0.06), in: Circle())
                    }
                    .buttonStyle(.plain)
                    .help("刷新本机网络列表")
                }
            } else if settings.mode == .publicRoom {
                field("房间列表", placeholder: "https://你的域名/lobby", text: $settings.lobbyURL)
                if loading && rooms.isEmpty {
                    HStack(spacing: 8) {
                        ProgressView().controlSize(.small)
                        Text("正在读取公共房间").font(S2MFont.f(12)).foregroundStyle(.secondary)
                    }.frame(minHeight: 34)
                } else if !error.isEmpty {
                    HStack(spacing: 8) {
                        Image(systemName: "exclamationmark.triangle.fill")
                        Text(error).lineLimit(2)
                    }.font(S2MFont.f(12)).foregroundStyle(.orange)
                } else if rooms.isEmpty {
                    Text(loaded ? "没有适合这个版本的房间。" : "选择“刷新”读取公共房间。")
                        .font(S2MFont.f(12)).foregroundStyle(.secondary)
                } else {
                    VStack(spacing: 0) {
                        ForEach(Array(rooms.enumerated()), id: \.element.id) { index, room in
                            if index > 0 { Divider().opacity(0.22) }
                            roomRow(room)
                        }
                    }
                }
                field("密码", placeholder: roomHasPassword ? "此房间需要密码" : "无密码可留空",
                      text: $settings.password, secure: true)
            } else if settings.mode == .direct {
                HStack(spacing: 10) {
                    field("IP / 域名", placeholder: "例如 192.168.1.10", text: $settings.host)
                    field("端口", placeholder: "24872", text: $settings.port).frame(width: 130)
                }
                field("密码", placeholder: "无密码可留空", text: $settings.password, secure: true)
            } else {
                nextendoPanel
            }

            if settings.mode != .nextendo {
                field("昵称", placeholder: "IT_K", text: $settings.nickname)
            }
            if settings.mode == .publicRoom && !settings.selectedName.isEmpty {
                Text("已选择：\(settings.selectedName)")
                    .font(S2MFont.f(11.5)).foregroundStyle(.tertiary).lineLimit(1)
            }
            if probeFresh {
                HStack(spacing: 8) {
                    Image(systemName: probing ? "hourglass" : probeOK ? "checkmark.circle.fill" : "xmark.octagon.fill")
                    Text(probing ? "正在连接 Eglantine 房间…" : probeMessage).lineLimit(2)
                }
                .font(S2MFont.f(12, .medium))
                .foregroundStyle(probing ? Color.secondary : probeOK ? S2M.green : S2M.red)
            }
        }
        .padding(.horizontal, 18).padding(.vertical, 16)
        .background(S2M.surface.opacity(0.75), in: RoundedRectangle(cornerRadius: 14))
        .overlay(RoundedRectangle(cornerRadius: 14).strokeBorder(Color.white.opacity(0.06)))
        .onAppear {
            networkInterfaces = S2MNetwork.ipv4Interfaces()
            if !s2mNextendoRuntimeReady && settings.mode == .nextendo {
                settings.mode = .lan
            }
            normalizeMode()
            if authorization.allows(.nextendo) && nextendo.state == 0 && !nextendo.busy {
                nextendo.refresh()
            }
        }
        .onChange(of: authorization.capabilities) {
            if !s2mNextendoRuntimeReady && settings.mode == .nextendo {
                settings.mode = .lan
            }
            normalizeMode()
            if authorization.allows(.nextendo) && nextendo.state == 0 && !nextendo.busy {
                nextendo.refresh()
            }
        }
        .onChange(of: settings.mode) { _, _ in
            if settings.mode == .lan { networkInterfaces = S2MNetwork.ipv4Interfaces() }
            if settings.mode == .nextendo && authorization.allows(.nextendo) {
                nextendo.refresh()
            }
        }
    }

    private func normalizeMode() {
        guard authorization.state == 2 else { return }
        if authorization.allows(settings.mode) {
            authorization.clearModeError()
            return
        }
        if authorization.allows(.publicRoom) {
            settings.mode = .publicRoom
            authorization.clearModeError()
        } else if authorization.allows(.lan) {
            settings.mode = .lan
            authorization.clearModeError()
        } else if s2mNextendoRuntimeReady && authorization.allows(.nextendo) {
            settings.mode = .nextendo
            authorization.clearModeError()
        } else {
            authorization.showModeError("当前游戏尚未授权任何联机模式")
        }
    }

    private var nextendoPanel: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 9) {
                Image(systemName: nextendo.active ? "person.crop.circle.fill" :
                        "person.crop.circle.badge.exclamationmark")
                    .font(.system(size: 15, weight: .semibold))
                    .foregroundStyle(nextendo.active ? S2M.green : Color.orange)
                VStack(alignment: .leading, spacing: 2) {
                    Text(nextendo.hasCachedLogin ? nextendo.username : "Nextendo")
                        .font(S2MFont.f(13, .medium))
                    if !nextendo.friendCode.isEmpty {
                        Text(nextendo.friendCode)
                            .font(.system(size: 11.5, design: .monospaced))
                            .foregroundStyle(.secondary)
                    }
                }
                Spacer(minLength: 8)
                Text(nextendo.stateLabel)
                    .font(S2MFont.f(11.5, .semibold))
                    .foregroundStyle(nextendo.active ? S2M.green : .secondary)
            }

            Text(nextendo.summary)
                .font(S2MFont.f(12))
                .foregroundStyle(nextendo.state == 4 ? S2M.red :
                                   nextendo.state == 5 ? Color.orange : .secondary)
                .fixedSize(horizontal: false, vertical: true)

            if !s2mNextendoRuntimeReady {
                HStack(spacing: 8) {
                    Image(systemName: "hammer.fill")
                    Text("Nextendo 游戏传输层尚未接通；账号与授权可以先行配置。")
                }
                .font(S2MFont.f(12))
                .foregroundStyle(Color.orange)
            }

            HStack(spacing: 8) {
                if nextendo.active || nextendo.hasCachedLogin {
                    Button("重新检查") { nextendo.refresh() }
                        .buttonStyle(.plain)
                    Button("退出 Nextendo") { nextendo.signOut() }
                        .buttonStyle(.plain)
                        .foregroundStyle(.secondary)
                } else {
                    Button("登录 Nextendo") { nextendo.signIn() }
                        .buttonStyle(.plain)
                        .font(S2MFont.f(12.5, .semibold))
                        .padding(.horizontal, 13).padding(.vertical, 7)
                        .background(S2M.green.opacity(0.18), in: Capsule())
                }
                if nextendo.busy {
                    ProgressView().controlSize(.small)
                }
                Spacer()
            }
            .font(S2MFont.f(12.5, .semibold))
            .disabled(nextendo.busy || !nextendo.configured)
        }
        .padding(12)
        .background(Color.black.opacity(0.16), in: RoundedRectangle(cornerRadius: 9))
        .overlay(RoundedRectangle(cornerRadius: 9).strokeBorder(Color.white.opacity(0.07)))
    }

    private var status: String {
        switch settings.mode {
        case .lan: return "本地"
        case .publicRoom: return "Eglantine"
        case .direct: return settings.choiceHost.isEmpty ? "未填写地址" : settings.choiceHost
        case .nextendo: return nextendo.stateLabel
        }
    }

    private var roomHasPassword: Bool {
        rooms.first { $0.address == settings.selectedHost && String($0.port) == settings.selectedPort }?.hasPassword == true
    }

    private var probeFresh: Bool {
        !probeSignature.isEmpty && probeSignature == settings.signature
    }

    private func field(_ label: String, placeholder: String, text: Binding<String>,
                       secure: Bool = false) -> some View {
        HStack(spacing: 10) {
            Text(label).font(S2MFont.f(12.5)).foregroundStyle(.secondary)
                .frame(width: 68, alignment: .leading)
            Group {
                if secure { SecureField(placeholder, text: text) }
                else { TextField(placeholder, text: text) }
            }
            .textFieldStyle(.plain).font(S2MFont.f(13))
            .padding(.horizontal, 11).padding(.vertical, 8)
            .background(Color.black.opacity(0.18), in: RoundedRectangle(cornerRadius: 7))
            .overlay(RoundedRectangle(cornerRadius: 7).strokeBorder(Color.white.opacity(0.08)))
        }
    }

    private func roomRow(_ room: S2MRoom) -> some View {
        let selected = room.address == settings.selectedHost && String(room.port) == settings.selectedPort
        return Button { settings.choose(room) } label: {
            HStack(spacing: 10) {
                Image(systemName: selected ? "checkmark.circle.fill" : "circle")
                    .foregroundStyle(selected ? S2M.green : Color.secondary)
                VStack(alignment: .leading, spacing: 2) {
                    HStack(spacing: 6) {
                        Text(room.name).font(S2MFont.f(13, .medium)).lineLimit(1)
                        if room.hasPassword == true {
                            Image(systemName: "lock.fill").font(.system(size: 9)).foregroundStyle(.secondary)
                        }
                    }
                    Text("\(room.address):\(room.port)  ·  \(room.players?.count ?? 0)/\(room.maxPlayers ?? 0)")
                        .font(S2MFont.f(11.5)).foregroundStyle(.secondary).lineLimit(1)
                }
                Spacer(minLength: 8)
            }
            .padding(.vertical, 9).contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }

    private func refresh() {
        guard let url = URL(string: settings.lobbyURL), !settings.lobbyURL.isEmpty else {
            error = "房间列表地址无效"; return
        }
        loading = true; error = ""
        var request = URLRequest(url: url)
        request.setValue("1", forHTTPHeaderField: "api-version")
        request.timeoutInterval = 15
        URLSession.shared.dataTask(with: request) { data, response, failure in
            DispatchQueue.main.async {
                loading = false; loaded = true
                if let failure { error = failure.localizedDescription; return }
                guard let http = response as? HTTPURLResponse, (200..<300).contains(http.statusCode),
                      let data else { error = "房间列表暂时不可用"; return }
                do {
                    rooms = try JSONDecoder().decode(S2MLobby.self, from: data).rooms
                        .filter { $0.netVersion == 1 && $0.matchesGame }
                    if settings.selectedHost.isEmpty, let first = rooms.first { settings.choose(first) }
                } catch {
                    self.error = "房间列表格式不正确"
                }
            }
        }.resume()
    }

    private func probeRoom() {
        guard let probe = Self.probe, !settings.choiceHost.isEmpty,
              let port = UInt32(settings.choicePort), port > 0, port <= 65535 else {
            probeSignature = settings.signature
            probeOK = false
            probeMessage = "房间地址或端口无效"
            return
        }
        let signature = settings.signature
        let host = settings.choiceHost, nickname = settings.nickname,
            password = settings.password
        probing = true
        probeSignature = signature
        probeMessage = ""
        DispatchQueue.global(qos: .userInitiated).async {
            var code: Int32 = 0
            var buffer = [CChar](repeating: 0, count: 512)
            let result = host.withCString { h in
                nickname.withCString { n in
                    password.withCString { p in
                        "".withCString { token in
                            probe(h, port, n, p, token, &code, &buffer, UInt(buffer.count))
                        }
                    }
                }
            }
            let message = String(cString: buffer)
            DispatchQueue.main.async {
                probing = false
                guard signature == settings.signature else { return }
                probeOK = result == 0
                probeMessage = message.isEmpty ? (result == 0 ? "连接成功" : "连接失败") : message
            }
        }
    }
}

/// Cloud saves, as nxnative's window has them: a folder the save is synced through (dm/host/save_sync.h), kept in this app's preferences as cloudSaves.folder, which launcher.c
/// puts into DM_SAVE_SYNC before the host starts; a DM_SAVE_SYNC an env file or the launch environment set wins, and is shown.
private struct CloudSavesCard: View {
    @AppStorage("cloudSaves.folder") private var folder = ""
    private let fixed: String? = {
        let env = ProcessInfo.processInfo.environment
        let keys = ((env["DM_ENV_FILE_KEYS"] ?? "") + " " + (env["DM_ENV_LAUNCH_KEYS"] ?? "")).split(separator: " ")
        return keys.contains("DM_SAVE_SYNC") || env["DM_SAVE_SYNC"] != nil ? env["DM_SAVE_SYNC"] : nil
    }()
    static let drive = NSHomeDirectory() + "/Library/Mobile Documents/com~apple~CloudDocs"

    var body: some View {
        HStack(alignment: .center, spacing: 16) {
            VStack(alignment: .leading, spacing: 3) {
                Text("云存档").font(S2MFont.f(14, .medium))
                Text(fixed.map { "\(Self.shown($0)) (env.txt)" } ?? (folder.isEmpty ? "关闭：存档只保存在这台 Mac" : Self.shown(folder)))
                    .font(S2MFont.f(12)).foregroundStyle(.secondary).lineLimit(1).truncationMode(.head)
            }
            Spacer(minLength: 12)
            if fixed == nil {
                if !folder.isEmpty { Button("关闭") { folder = "" }.buttonStyle(.plain).font(S2MFont.f(13, .semibold)).foregroundStyle(.secondary) }
                Button { choose() } label: {
                    Text(folder.isEmpty ? "选择文件夹…" : "更改…").font(S2MFont.f(13, .semibold)).lineLimit(1).fixedSize()
                        .padding(.horizontal, 16).padding(.vertical, 8)
                        .background(Color.white.opacity(0.06), in: Capsule()).overlay(Capsule().strokeBorder(Color.white.opacity(0.1)))
                }
                .buttonStyle(.plain)
            }
        }
        .padding(.horizontal, 18).padding(.vertical, 13).frame(minHeight: 52)
        .background(S2M.surface.opacity(0.75), in: RoundedRectangle(cornerRadius: 14))
        .overlay(RoundedRectangle(cornerRadius: 14).strokeBorder(Color.white.opacity(0.06)))
    }

    private func choose() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true; panel.canChooseFiles = false; panel.allowsMultipleSelection = false; panel.canCreateDirectories = true
        panel.prompt = "用于云存档"
        panel.message = "iPhone 应用在其启动器“云存档”中选择的文件夹"
        panel.directoryURL = URL(fileURLWithPath: folder.isEmpty ? Self.drive : folder)
        if panel.runModal() == .OK, let url = panel.url { folder = url.path }
    }

    static func shown(_ path: String) -> String {   // a path under iCloud Drive as the Finder names it
        guard path == drive || path.hasPrefix(drive + "/") else { return path }
        return (["iCloud 云盘"] + path.dropFirst(drive.count).split(separator: "/").map(String.init)).joined(separator: " › ")
    }
}

// Newer nxnative launcher homes use this name, but their iOS Launcher.swift (which defines it) is not
// part of the Mac build. Route the name to the Mac card above so LauncherHome compiles unchanged.
struct CloudSavesSection: View {
    var body: some View { CloudSavesCard() }
}

private final class Launcher: NSObject, NSApplicationDelegate, NSWindowDelegate {
    let model: LauncherModel
    var window: NSWindow?
    var play = false

    init(_ model: LauncherModel) { self.model = model }

    func applicationDidFinishLaunching(_ n: Notification) {
        let name = info("CFBundleName") ?? "Game"
        let menu = NSMenu(), item = NSMenuItem(), app = NSMenu()
        app.addItem(withTitle: "关闭窗口", action: #selector(NSWindow.performClose(_:)), keyEquivalent: "w")
        app.addItem(withTitle: "退出 \(name)", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        item.submenu = app; menu.addItem(item); NSApp.mainMenu = menu
        // Hermit's look: no title bar or window buttons (the X in the view closes it), dark, moved by its background
        let w = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 720), styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView], backing: .buffered, defer: false)
        w.title = name; w.isReleasedWhenClosed = false; w.delegate = self
        w.titlebarAppearsTransparent = true; w.titleVisibility = .hidden; w.isMovableByWindowBackground = true
        for b in [NSWindow.ButtonType.closeButton, .miniaturizeButton, .zoomButton] { w.standardWindowButton(b)?.isHidden = true }
        w.appearance = NSAppearance(named: .darkAqua); w.backgroundColor = NSColor(red: 0.055, green: 0.055, blue: 0.06, alpha: 1)
        w.contentMinSize = NSSize(width: 560, height: 480)
        window = w
        if let screen = w.screen ?? NSScreen.main {
            let h = min(720, screen.visibleFrame.height - 40)
            w.setFrame(NSRect(x: screen.visibleFrame.midX - 300, y: screen.visibleFrame.midY - h / 2, width: 600, height: h), display: false)
        }
        w.contentView = NSHostingView(rootView: LauncherView(m: model, done: { [weak self] in self?.finish($0) }, fit: { _ in }))
        // no activation and no ordering in front of another app's windows: LaunchServices activates an app opened from Finder or the Dock (applicationDidBecomeActive), open -g does not
        if NSApp.isActive { w.makeKeyAndOrderFront(nil) } else { w.orderBack(nil) }
    }
    func applicationDidBecomeActive(_ n: Notification) { window?.makeKeyAndOrderFront(nil) }
    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {   // ⌘Q, or a logout or restart: the app ends without the game (exit 0, as Quit)
        fputs("launcher: quit without starting the game\n", stderr)
        return .terminateNow
    }
    func windowWillClose(_ n: Notification) { finish(false) }

    func finish(_ play: Bool) {
        guard let w = window else { return }
        window = nil; self.play = play
        // The main thread blocks in launcher.c's waitpid once run() returns, so the window leaves the screen now (no fade-out), and dmMacLauncher flushes the order-out
        w.animationBehavior = .none
        w.delegate = nil; w.orderOut(nil)
        NSApp.stop(nil)
        NSApp.postEvent(NSEvent.otherEvent(with: .applicationDefined, location: .zero, modifierFlags: [], timestamp: 0, windowNumber: 0, context: nil, subtype: 0, data1: 0, data2: 0)!, atStart: true)
    }
}

enum LauncherWindowLayout {   // nxnative's (dm/ios/tests/launcher_layout_check.swift checks it)
    static func fitted(_ frame: NSRect, extraHeight: CGFloat, visible: NSRect) -> NSRect {
        let top = min(frame.maxY, visible.maxY)
        let height = min(frame.height + extraHeight, top - visible.minY)
        return NSRect(x: frame.minX, y: top - height, width: frame.width, height: height)
    }
}

// 1: Play (the window's settings are in the environment), 0: the player quit, 2: no window (no launcher.json, or "Show before playing" off): launcher.c applies the saved choices
@_cdecl("dm_mac_microphone_consent")
public func dmMacMicrophoneConsent() -> Int32 {
    switch AVAudioApplication.shared.recordPermission {
    case .granted: return 1
    case .denied: return 0
    default:
        let done = DispatchSemaphore(value: 0)
        var allowed = false
        AVAudioApplication.requestRecordPermission { granted in
            allowed = granted
            done.signal()
        }
        done.wait()
        return allowed ? 1 : 0
    }
}

// Older nxnative Mac launchers call this before opening the window. Record the settings already fixed
// by the launch environment so launcher.c can distinguish them from values read out of an env.txt.
@_cdecl("dm_mac_record_launch_keys")
public func dmMacRecordLaunchKeys() {
    guard let url = Bundle.main.resourceURL?.appendingPathComponent("dm/launcher.json"),
          let data = try? Data(contentsOf: url),
          let file = try? JSONDecoder().decode(SettingsFile.self, from: data) else { return }
    let env = ProcessInfo.processInfo.environment
    let keys = file.settings.compactMap { env[$0.env] == nil ? nil : $0.env }.joined(separator: " ")
    setenv("DM_ENV_LAUNCH_KEYS", keys, 1)
}

// Newer nxnative Mac launchers expose --update-prewarm and call this symbol from launcher.c.
// Hermit disables the automatic prewarm upload and has no update row in its window, so keep
// the command-line hook present without enabling a network upload path.
@_cdecl("dm_prewarm_manifest_update_cli")
public func dmPrewarmManifestUpdateCLI() -> Int32 {
    fputs("launcher: prewarm manifest updates are disabled in this build\n", stderr)
    return 1
}

@_cdecl("dm_mac_launcher")
public func dmMacLauncher() -> Int32 {
    guard let url = Bundle.main.resourceURL?.appendingPathComponent("dm/launcher.json"), let data = try? Data(contentsOf: url) else { return 2 }
    guard let file = try? JSONDecoder().decode(SettingsFile.self, from: data), !file.settings.isEmpty else { fputs("[RED] launcher: dm/launcher.json cannot be read; starting the game\n", stderr); return 2 }
    if (UserDefaults.standard.object(forKey: "window.show") as? Bool) == false && !NSEvent.modifierFlags.contains(.option) {
        fputs("launcher: settings window off (hold Option at launch to show it)\n", stderr)
        return 2
    }
    let model = LauncherModel(file.settings)
    let app = NSApplication.shared, launcher = Launcher(model)
    app.setActivationPolicy(.regular)
    app.delegate = launcher
    fputs("launcher: \(file.settings.count) settings shown\n", stderr)
    app.run()
    CATransaction.flush()
    app.setActivationPolicy(.prohibited)   // the host is the game's app from here on
    guard launcher.play else { fputs("launcher: quit without starting the game\n", stderr); return 0 }
    model.apply()
    return 1
}
