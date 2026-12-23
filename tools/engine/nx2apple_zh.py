#!/usr/bin/env python3
"""Translate the NX2Apple v1.5.4 iPad startup page and its settings.

Usage: nx2apple_zh.py <NX2Apple engine checkout>

Only complete Swift string literals are replaced, never identifiers or parts of
longer debug messages. Technical names such as MetalFX and HDR stay unchanged.
The script is idempotent.
"""

from pathlib import Path
import re
import sys


STRING = re.compile(r'"(?:\\.|[^"\\])*"')


def translate(path: Path, table) -> int:
    text = path.read_text(encoding="utf-8")
    count = 0

    def one(match):
        nonlocal count
        body = match.group(0)[1:-1]
        if body not in table:
            return match.group(0)
        count += 1
        return '"' + table[body] + '"'

    path.write_text(STRING.sub(one, text), encoding="utf-8")
    return count


def replace_visible_text(path: Path, table) -> int:
    """Replace user-facing prefixes inside interpolated Swift literals."""
    text = path.read_text(encoding="utf-8")
    count = 0
    for english, chinese in table.items():
        count += text.count(english)
        text = text.replace(english, chinese)
    if count:
        path.write_text(text, encoding="utf-8")
    return count


def settings_zh(nx: Path) -> int:
    """Translate the remaining player-facing rows in the shared settings table."""
    path = nx / "dm/games/settings.tsv"
    rows = []
    changed = 0
    sections = {"游戏": "Game", "性能": "Performance", "控制": "Controls", "网络": "Network"}
    labels = {
        "DM_VARIABLE_STEP": "可变帧率",
        "DM_PRESENT_INTERVAL": "帧率",
        "DM_DISPLAY_RES": "电视分辨率",
        "DM_VIEWPORT_CUSTOM": "自定义画面区域",
        "DM_VIEWPORT_SCALE": "画面大小",
        "DM_VIEWPORT_X": "水平位置",
        "DM_VIEWPORT_Y": "垂直位置",
        "DM_ROTATION": "屏幕方向",
        "DM_AUDIO_MIX": "与其他 App 混合音频",
        "DM_TOUCH_SIZE": "触控按键大小",
        "DM_TOUCH_STICK": "左摇杆位置",
        "DM_MENU_BUTTON": "菜单按钮",
        "DM_NVN_PREFETCH": "着色器预取",
        "DM_BC6H_RGB9E5": "HDR 纹理降采样",
    }
    notes = {
        "DM_VARIABLE_STEP": "按每帧实际耗时推进游戏；高负载场景可在 30 到 60 帧之间运行。",
        "DM_DISPLAY_RES": "更高的分辨率会绘制更多像素：速度更慢，发热也更高。",
        "DM_VIEWPORT_CUSTOM": "在横屏时调整画面的大小和位置，同时保持画面比例和触控按键位置不变。",
        "DM_VIEWPORT_SCALE": "相对于横屏适配大小。",
        "DM_VIEWPORT_X": "负值向左移动，正值向右移动。",
        "DM_VIEWPORT_Y": "负值向上移动，正值向下移动。",
        "DM_AUDIO_MIX": "让游戏声音与其他 App 同时播放，而不是停止其他 App。",
        "DM_TOUCH_SIZE": "屏幕触控按键的大小；如果当前尺寸放不下，会自动缩小到中等。",
        "DM_TOUCH_STICK": "屏幕触控按键中左摇杆的位置。",
        "DM_NVN_PREFETCH": "在后台加载每个程序的着色器库，无论当前绘制是否使用它们。",
        "DM_BC6H_RGB9E5": "在没有硬件 BC 纹理的设备上节省内存，但 HDR 纹理精度会略微降低。",
    }
    options = {
        "Original": "原始",
        "Recommended": "推荐",
        "Smooth": "平滑",
        "40 fps": "40 帧",
        "30 fps": "30 帧",
        "60 fps": "60 帧",
        "120 fps": "120 帧",
        "Automatic": "自动",
        "Landscape": "横屏",
        "Portrait": "竖屏",
        "Portrait full screen": "竖屏全屏",
        "竖屏 full screen": "竖屏全屏",
        "Small": "小",
        "Medium": "中",
        "Large": "大",
        "Corner": "角落",
        "Higher": "上方",
        "Inward": "内侧",
        "Dimmed": "变暗",
        "Auto-hide": "自动隐藏",
        "Off": "关闭",
        "Game's HDR": "游戏 HDR",
    }

    for line in path.read_text(encoding="utf-8").splitlines(keepends=True):
        ending = "\n" if line.endswith("\n") else ""
        body = line[:-1] if ending else line
        fields = body.split("\t")
        if len(fields) >= 7:
            old = fields[0]
            fields[5] = sections.get(fields[5], fields[5])
            if old in labels and fields[6] != labels[old]:
                fields[6] = labels[old]
            if len(fields) >= 8 and old in notes and fields[7] != notes[old]:
                fields[7] = notes[old]
            for english, chinese in options.items():
                fields[2] = fields[2].replace(english, chinese)
            out = "\t".join(fields) + ending
            if out != line:
                changed += 1
            rows.append(out)
        else:
            rows.append(line)

    if changed:
        path.write_text("".join(rows), encoding="utf-8")
    return changed


def main() -> None:
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    nx = Path(sys.argv[1]).resolve()
    src = nx / "dm/ios/Sources"
    if not src.is_dir():
        raise SystemExit(f"{src}: no iOS launcher sources")

    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import patch as common
    common.settings_zh(nx)
    common.settings_rows_zh(nx)
    common.game_marks_zh(nx)

    settings = nx / "dm/games/settings.tsv"
    rows = []
    for line in settings.read_text(encoding="utf-8").splitlines(keepends=True):
        fields = line.rstrip("\n").split("\t")
        if len(fields) >= 6:
            fields[5] = {"游戏": "Game", "性能": "Performance", "控制": "Controls", "网络": "Network"}.get(fields[5], fields[5])
        rows.append("\t".join(fields) + ("\n" if line.endswith("\n") else ""))
    settings.write_text("".join(rows), encoding="utf-8")
    settings_changed = settings_zh(nx)

    launcher = {
        "Custom game data selected": "已选择自定义游戏数据",
        "Game data": "游戏数据",
        "Pick the game's romfs.img or its RomFS folder. An external drive or iCloud Drive works. The app remembers the choice, and a re-signed build asks once more.":
            "选择游戏的 romfs.img 或 RomFS 文件夹。外置硬盘或 iCloud Drive 也可使用。App 会记住此选择；重新签名后可能需要再选一次。",
        "This app's folder": "App 内置目录",
        "Choose…": "选择…",
        "Change…": "更改…",
        "Choose a Different Location…": "选择其他位置…",
        "Use App's Own Data": "使用 App 自带数据",
        "Cloud saves": "云存档",
        "Cloud saves enabled": "已启用云存档",
        "Choose a folder in iCloud Drive, and the same one in the Mac app's Cloud saves. The save comes in when the game starts and goes out after each save; a save that is replaced is kept in save-backups.":
            "在 iCloud Drive 中选择一个文件夹，并在 Mac App 的“云存档”中选择同一个文件夹。游戏启动时会载入云存档，每次保存后会同步到云端；被替换的存档会保留在 save-backups 中。",
        "Choose Folder…": "选择文件夹…",
        "Choose Another Folder…": "选择其他文件夹…",
        "Turn Off Cloud Saves": "关闭云存档",
        "Saved. The game uses this location when you press Play.": "已保存。开始游戏后将使用此位置。",
        "That location could not be remembered — try a different one.": "无法记住此位置，请选择其他位置。",
        "That location could not be opened — try a different one.": "无法打开此位置，请选择其他位置。",
        "Saved. The game uses this folder when you press Play.": "已保存。开始游戏后将使用此文件夹。",
        "That folder could not be remembered — try a different one.": "无法记住此文件夹，请选择其他文件夹。",
        "That folder could not be opened — try a different one.": "无法打开此文件夹，请选择其他文件夹。",
        "The location you picked before is no longer readable (the app was signed differently). Please choose it again.":
            "之前选择的位置已无法读取（App 签名可能已变化），请重新选择。",
        "The folder you chose before is no longer readable. Please choose it again.": "之前选择的文件夹已无法读取，请重新选择。",
        "iPhone": "本机",
        "Cancel": "取消",
        "Play This iPhone's Save": "使用本机存档",
        "Try Again": "重试",
        "Play Without Sending": "不发送，直接开始",
        "Game": "游戏",
        "Ver.": "版本",
        "Memory available": "可用内存",
        "Back": "返回",
        "Back to game settings": "返回游戏设置",
        "Advanced settings": "高级设置",
        "Play": "开始游戏",
        "Checking the cloud save…": "正在检查云存档…",
        "Play Without It": "不使用云存档开始",
        "Ver. \\((info(\"CFBundleShortVersionString\") as? String) ?? \"1.0\")":
            "版本 \\((info(\"CFBundleShortVersionString\") as? String) ?? \"1.0\")",
    }

    row = {
        "Set at launch": "启动参数已固定",
        "Set by an env file": "环境文件已固定",
        "On": "开启",
        "Off": "关闭",
        "Reset": "重置",
        "Advanced settings": "高级设置",
        "1 changed": "已修改 1 项",
        "\\(changed) changed": "已修改 \\(changed) 项",
        "Opens advanced settings": "打开高级设置",
        "Custom LAN peer addresses set": "已设置自定义局域网玩家地址",
        "Players on this network": "局域网中的玩家",
        "Addresses of the other players, separated by commas, when they do not appear on their own. Each must be on this Wi-Fi or Ethernet.":
            "当其他玩家没有自动出现时，可填写他们的地址，用逗号分隔。每台设备都必须位于同一 Wi-Fi 或以太网。",
        "Update": "更新",
        "Checking GitHub…": "正在检查 GitHub…",
        "Updated (\\(n.formatted()) pipelines). New pipelines prepare on next launch.": "已更新（\\(n.formatted()) 条管线）。新管线会在下次启动时准备。",
        "Already up to date (\\(n.formatted()) pipelines).": "已是最新（\\(n.formatted()) 条管线）。",
        "Already up to date.": "已是最新。",
        "No online prewarm list for this game yet.": "此游戏暂时没有在线预热列表。",
        "Update failed: \\(message)": "更新失败：\\(message)",
        "Network": "网络",
        "Env file": "环境文件",
        "Env files": "环境文件",
        "Show in Finder": "在访达中显示",
        "Reset to Tested Defaults": "恢复已测试默认值",
        "Every setting goes back to what this game was tested with. Your choices are forgotten when you press Play.":
            "所有设置都会恢复为此游戏的已测试值。开始游戏后，当前选择将被忘记。",
        "Changed. Tested default: \\(defaultLabel)": "已修改。已测试默认值：\\(defaultLabel)",
        "Tested default: \\(defaultLabel)": "已测试默认值：\\(defaultLabel)",
        "Reset \\(s.label) to its tested default, \\(defaultLabel)": "将\\(s.label)重置为已测试默认值\\(defaultLabel)",
        "About \\(title)": "关于\\(title)",
        "Packed into the app (Contents/Resources": "已打包到 App（Contents/Resources",
        "Packed into the app (dm/env.txt)": "已打包到 App（dm/env.txt）",
    }

    users = {
        "Game": "游戏",
        "User": "用户",
        "Chooses who plays when the game starts. Each user keeps separate account save data and cloud sync; games that show an in-game user picker see all users together.":
            "选择开始游戏时使用哪名用户。每个用户都有独立的账号存档和云同步；游戏内显示用户选择时，会列出全部用户。",
        "Set at launch or by an env file (User \\(selectedSlot + 1))": "已由启动参数或环境文件固定（用户 \\(selectedSlot + 1)）",
        "Set in env.txt (User \\(selectedSlot + 1))": "已在 env.txt 中固定（用户 \\(selectedSlot + 1)）",
        "User list could not be read; using User 1.": "无法读取用户列表，当前使用用户 1。",
        "User \\(selectedSlot + 1) of \\(users.count)": "用户 \\(selectedSlot + 1)，共 \\(users.count) 个",
        "Add User…": "添加用户…",
        "Rename…": "重命名…",
        "Show Save in Finder": "在访达中显示存档",
        "Add User": "添加用户",
        "Name (optional)": "名称（可选）",
        "Add": "添加",
        "Cancel": "取消",
        "Up to 32 UTF-8 bytes. Leave blank for Player \\(nextFreeNumber()).": "最多 32 个 UTF-8 字节。留空则使用“玩家 \\(nextFreeNumber())”。",
        "Rename User \\(selectedSlot + 1)": "重命名用户 \\(selectedSlot + 1)",
        "Name (blank for default)": "名称（留空使用默认名称）",
        "Save": "保存",
        "Up to 32 UTF-8 bytes. Leave blank for \\(selectedSlot == 0 ? \"Player\" : \"Player \\(selectedSlot + 1)\").":
            "最多 32 个 UTF-8 字节。留空则使用\\(selectedSlot == 0 ? \"“玩家”\" : \"“玩家 \\(selectedSlot + 1)”\")。",
        " DM_NICK in the environment currently overrides User 1.": " 当前环境变量 DM_NICK 会覆盖用户 1 的名称。",
        "Optional nickname (up to 32 UTF-8 bytes). Leave blank for Player \\(nextFreeNumber()).": "可选昵称（最多 32 个 UTF-8 字节）。留空则使用“玩家 \\(nextFreeNumber())”。",
        "Player \\(nextFreeNumber())": "玩家 \\(nextFreeNumber())",
        "\\(entry.name) (User \\(entry.number))": "\\(entry.name)（用户 \\(entry.number)）",
        "Player \\(entry.number)": "玩家 \\(entry.number)",
        "The user could not be saved.": "无法保存用户。",
        "The name could not be saved.": "无法保存名称。",
        "Invalid name": "名称无效",
        "Names must be 1 to 32 UTF-8 bytes without control characters.": "名称必须为 1 至 32 个 UTF-8 字节，且不能包含控制字符。",
        "Could not add user": "无法添加用户",
        "The user list could not be saved.": "无法保存用户列表。",
        "Rename User \\(entry.number)": "重命名用户 \\(entry.number)",
        "Player": "玩家",
        "Could not rename user": "无法重命名用户",
        "Non-default user selected": "已选择非默认用户",
    }

    save = {
        "another device": "另一台设备",
        "This \\(here)'s: \\(Self.when(localSaved)), \\(Self.size(localSize))": "本机存档：\\(Self.when(localSaved))，\\(Self.size(localSize))",
        "The \\(cloudDeviceKind)'s in iCloud: \\(Self.when(cloudSaved)), \\(Self.size(cloudSize))": "iCloud 中\\(cloudDeviceKind)的存档：\\(Self.when(cloudSaved))，\\(Self.size(cloudSize))",
        "Which save do you want to play?": "要使用哪一份存档？",
        "Both this \\(here)'s save and the one in iCloud changed since they were last the same. The newer one is not always the one with more progress: ":
            "本机存档和 iCloud 存档在上次同步后都发生了变化。时间较新的存档不一定进度更多：",
        "a new game saved a minute later is newer. The one you don't pick is kept in the save's backups folder.":
            "刚创建一分钟的新游戏也可能更新时间更晚。未被选中的存档会保留在存档备份文件夹中。",
        "No cloud save found": "没有找到云存档",
        "This \\(here) synced a save here before, but iCloud shows none now: not listed yet (often after choosing the folder again), or removed. ":
            "本机之前同步过存档，但 iCloud 当前没有显示：可能尚未列出（重新选择文件夹后常见），也可能已被删除。",
        "Sending replaces any save iCloud has not shown yet.": "发送会替换 iCloud 尚未显示的任何存档。",
        "Send This \\(here)'s Save": "发送本机存档",
        "The cloud save didn't come": "云存档未能载入",
        "iCloud didn't deliver this game's save in \\(Self.waitMs / 1000) seconds. If you play this \\(here)'s save now, it is not sent to iCloud ":
            "iCloud 未能在 \\(Self.waitMs / 1000) 秒内提供此游戏的存档。现在使用本机存档开始，本次进度不会发送到 iCloud，",
        "until it has been compared with the cloud's at a later start.": "直到之后启动并与云存档比较后才会同步。",
    }

    prewarm = {
        "Contribute prewarm lists automatically": "自动贡献预热列表",
        "Sends pso_user.tsv, the game title ID, and version to the nxnative inbox.": "将 pso_user.tsv、游戏 Title ID 和版本发送到 nxnative 的收集端。",
        "Update prewarm list": "更新预热列表",
        "Download the latest community prewarm list from GitHub.": "从 GitHub 下载最新的社区预热列表。",
        "Downloaded list active (\\(count.formatted()) pipelines).": "已启用下载的预热列表（\\(count.formatted()) 条管线）。",
        "Downloaded prewarm list active.": "已启用下载的预热列表。",
        "Prewarm list location is unavailable.": "预热列表位置不可用。",
        "Downloaded file is not a valid prewarm list.": "下载的文件不是有效的预热列表。",
        "Unexpected server response.": "服务器响应异常。",
        "Already up to date.": "已是最新。",
        "Already up to date (\\(n.formatted()) pipelines).": "已是最新（\\(n.formatted()) 条管线）。",
        "No online prewarm list for this game yet.": "此游戏暂时没有在线预热列表。",
        "Could not save prewarm list: \\(error.localizedDescription)": "无法保存预热列表：\\(error.localizedDescription)",
        "Server returned HTTP \\(http.statusCode).": "服务器返回 HTTP \\(http.statusCode)。",
        "Updated (\\(n.formatted()) pipelines). New pipelines prepare on next launch.":
            "已更新（\\(n.formatted()) 条管线）。新管线会在下次启动时准备。",
        "Update failed: \\(message)": "更新失败：\\(message)",
        "Checking GitHub…": "正在检查 GitHub…",
    }

    total = 0
    total += translate(src / "Launcher.swift", launcher)
    total += translate(src / "LauncherRow.swift", row)
    total += translate(src / "LauncherUsers.swift", users)
    total += translate(src / "SaveSyncReport.swift", save)
    total += translate(src / "PrewarmUpload.swift", prewarm)
    total += translate(src / "LauncherSettings.swift", {"Game": "游戏"})
    total += replace_visible_text(src / "Launcher.swift", {
        '"Ver. \\(': '"版本 \\(',
    })
    total += replace_visible_text(src / "LauncherUsers.swift", {
        '"Up to 32 UTF-8 bytes. Leave blank for': '"最多 32 个 UTF-8 字节。留空则使用',
        '? "Player" : "Player \\(': '? "玩家" : "玩家 \\(',
    })
    total += replace_visible_text(src / "LauncherRow.swift", {
        'Text(section).font(.headline)':
            'Text((["Game": "游戏", "Controls": "控制", "Performance": "性能", "Network": "网络"][section] ?? section)).font(.headline)',
    })
    print(f"NX2Apple startup Chinese: {total} string literals; settings rows: {settings_changed}")


if __name__ == "__main__":
    main()
