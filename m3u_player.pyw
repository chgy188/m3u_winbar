# -*- coding: utf-8 -*-
"""极简 m3u 播放器：Ctrl+V 粘贴链接/文件 -> 解析 -> 分类/频道列表 -> mpv 播放"""
import os
import re
import json
import shutil
import zipfile
import queue
import subprocess
import threading
import tkinter as tk
from tkinter import ttk, messagebox, font as tkfont
from urllib.request import Request, urlopen
from urllib.parse import urljoin, urlsplit

# Windows API for console window management
if os.name == 'nt':
    import ctypes
    from ctypes import wintypes

URL_RE = re.compile(r'^[a-z][a-z0-9+.-]*://', re.I)
ATTR_RE = re.compile(r'([a-zA-Z0-9_-]+)="([^"]*)"')
SUB_ARGS = ['--sub-auto=all']
DEFAULT_UA = ('Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 '
              '(KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36')
MIN_W, MAX_W = 250, 320


# Windows console window management
def _show_console():
    """显示控制台窗口（Windows）"""
    if os.name != 'nt':
        return
    try:
        kernel32 = ctypes.windll.kernel32
        user32 = ctypes.windll.user32
        # 分配新控制台
        kernel32.AllocConsole()
        # 重定向标准输出/错误到控制台
        import sys
        sys.stdout = open('CONOUT$', 'w', encoding='utf-8', errors='replace')
        sys.stderr = open('CONOUT$', 'w', encoding='utf-8', errors='replace')
        # 获取控制台窗口句柄并显示
        hwnd = kernel32.GetConsoleWindow()
        if hwnd:
            user32.ShowWindow(hwnd, 5)  # SW_SHOW = 5
            user32.SetForegroundWindow(hwnd)
    except Exception:
        pass


def _hide_console():
    """隐藏控制台窗口（Windows）"""
    if os.name != 'nt':
        return
    try:
        kernel32 = ctypes.windll.kernel32
        user32 = ctypes.windll.user32
        hwnd = kernel32.GetConsoleWindow()
        if hwnd:
            user32.ShowWindow(hwnd, 0)  # SW_HIDE = 0
        # 释放控制台
        kernel32.FreeConsole()
    except Exception:
        pass
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
HISTORY_PATH = os.path.join(BASE_DIR, 'm3u_history.json')
MPV_DIR = os.path.join(BASE_DIR, 'mpv')
LOCAL_MPV = os.path.join(MPV_DIR, 'mpv.exe' if os.name == 'nt' else 'mpv')
MPV_FALLBACK = ('https://github.com/mpv-player/mpv/releases/download/v0.42.0/'
                'mpv-v0.42.0-x86_64-pc-windows-msvc.zip')


def load_history():
    try:
        with open(HISTORY_PATH, encoding='utf-8') as f:
            data = json.load(f)
        if isinstance(data, list):
            return [str(x).strip() for x in data if str(x).strip()][:50]
    except (OSError, ValueError):
        pass
    # 兼容旧版单地址配置
    old = os.path.join(BASE_DIR, 'm3u_player.cfg')
    try:
        with open(old, encoding='utf-8') as f:
            s = f.read().strip()
        if s:
            return [s]
    except OSError:
        pass
    return []


def save_history(items):
    try:
        with open(HISTORY_PATH, 'w', encoding='utf-8') as f:
            json.dump(items[:50], f, ensure_ascii=False, indent=2)
    except OSError:
        pass


def find_mpv():
    if os.path.isfile(LOCAL_MPV):
        return LOCAL_MPV
    return shutil.which('mpv') or ''


def mpv_zip_url():
    try:
        req = Request('https://api.github.com/repos/mpv-player/mpv/releases/latest',
                      headers={'User-Agent': DEFAULT_UA})
        with urlopen(req, timeout=15) as r:
            data = json.load(r)
        for a in data.get('assets', []):
            n = a.get('name', '')
            if n.startswith('mpv-v') and n.endswith('-x86_64-pc-windows-msvc.zip') and 'pdb' not in n:
                return a['browser_download_url']
    except Exception:
        pass
    return MPV_FALLBACK


def download_mpv(log=lambda s: None):
    """下载官方 mpv 最小 ZIP 并解压到工作目录/mpv，返回 mpv.exe 路径"""
    url = mpv_zip_url()
    os.makedirs(MPV_DIR, exist_ok=True)
    tmp = os.path.join(BASE_DIR, 'mpv_download.zip')
    log('正在下载 mpv 最小环境…')
    req = Request(url, headers={'User-Agent': DEFAULT_UA})
    with urlopen(req, timeout=180) as r, open(tmp, 'wb') as f:
        while True:
            chunk = r.read(1 << 18)
            if not chunk:
                break
            f.write(chunk)
    with zipfile.ZipFile(tmp) as z:
        z.extractall(MPV_DIR)
    os.remove(tmp)
    exe = LOCAL_MPV if os.path.isfile(LOCAL_MPV) else ''
    if not exe:
        for root, _, files in os.walk(MPV_DIR):
            target = os.path.join(root, 'mpv.exe' if os.name == 'nt' else 'mpv')
            if os.path.isfile(target):
                exe = target
                break
    if not exe:
        raise RuntimeError('压缩包中未找到 mpv 可执行文件')
    log('mpv 已就绪: ' + exe)
    return exe


def read_source(src):
    """读取本地文件或 http(s) 链接，返回 (文本, 本地基准目录或基准URL)"""
    src = src.strip().strip('"').strip("'")
    if os.path.isfile(src):
        with open(src, 'rb') as f:
            data = f.read()
        base = os.path.dirname(os.path.abspath(src))
    elif URL_RE.match(src):
        req = Request(src, headers={'User-Agent': DEFAULT_UA})
        with urlopen(req, timeout=20) as r:
            data = r.read()
            base = r.geturl()
    else:
        raise ValueError('请输入本地 m3u 文件路径或 http(s) 链接')
    for enc in ('utf-8-sig', 'gbk', 'utf-8'):
        try:
            return data.decode(enc), base
        except UnicodeDecodeError:
            pass
    return data.decode('utf-8', 'ignore'), base


def parse_m3u(text, base=None):
    """解析 m3u/m3u8，返回 [{name, group, url}]"""
    channels, cur, group = [], None, None
    for raw in text.splitlines():
        line = raw.strip()
        if not line:
            continue
        if line.startswith('#EXTINF:'):
            payload = line[8:]
            name = payload.rsplit(',', 1)[1].strip() if ',' in payload else ''
            attrs = dict(ATTR_RE.findall(payload))
            cur = {
                'name': name or attrs.get('tvg-name') or '未命名',
                'group': attrs.get('group-title') or group or '未分类',
                'url': '',
            }
        elif line.startswith('#EXTGRP:'):
            group = line[8:].strip() or None
            if cur and group:
                cur['group'] = group
        elif line.startswith('#'):
            continue
        else:
            url = line
            # 相对地址补全：远程 m3u 用 urljoin，本地 m3u 用目录拼接
            if base and not URL_RE.match(url):
                if URL_RE.match(base):
                    url = urljoin(base, url)
                elif not url.startswith(('/', '\\')):
                    p = os.path.join(base, url)
                    if os.path.exists(p):
                        url = p
            if cur is None:
                cur = {
                    'name': os.path.basename(url) or '频道 %d' % (len(channels) + 1),
                    'group': group or '未分类',
                    'url': '',
                }
            cur['url'] = url
            channels.append(cur)
            cur = None
    return channels


class App:
    def __init__(self, root):
        self.root = root
        root.title('m3u 播放器')
        root.geometry('%dx%d+0+0' % (MIN_W, root.winfo_screenheight()))
        self.channels, self.visible = [], []
        self.groups = {}
        self.cat_labels, self.chan_labels = [], []
        self._updating = False
        self.user_width = None
        self.auto_width = 0
        self.proc = None
        self.q = queue.Queue()
        self.base_url = ''
        self.console_on = False
        self.show_cat = tk.BooleanVar(value=True)
        self.sub_on = tk.BooleanVar(value=True)
        self.sid = tk.StringVar(value='1')
        self.history = load_history()
        self.src = tk.StringVar(value=self.history[0] if self.history else '')
        self.status = tk.StringVar(value='Ctrl+V 粘贴 m3u 链接或文件路径')
        found_mpv = find_mpv()
        self.mpv = tk.StringVar(value=found_mpv or 'mpv')
        self.ua = tk.StringVar(value=DEFAULT_UA)
        self.ref = tk.StringVar(value='')
        self._build()
        self._apply_empty_state()
        root.bind('<Control-v>', self.paste)
        root.bind('<Control-V>', self.paste)
        root.bind('<Configure>', self._on_configure)
        root.protocol('WM_DELETE_WINDOW', self.close)
        root.update_idletasks()
        self._fit()
        if self.history:
            root.after(50, self.load)
        if not found_mpv:
            self.status.set('未检测到 mpv，正在自动下载最小环境…')
            root.after(100, lambda: threading.Thread(target=self._auto_mpv, daemon=True).start())

    def _auto_mpv(self):
        def say(s):
            try:
                self.root.after(0, self.status.set, s)
            except tk.TclError:
                pass
        try:
            exe = download_mpv(say)
            self.root.after(0, self.mpv.set, exe)
        except Exception as e:
            say('mpv 下载失败: %s' % e)
            self.root.after(0, lambda: messagebox.showwarning(
                'mpv 缺失', '自动下载失败，请在底部 mpv 输入框手动指定路径：%s' % e))

    def add_history(self, src):
        src = src.strip()
        if not src or src == '(剪贴板内容)':
            return
        self.history = [src] + [x for x in self.history if x != src]
        self.history = self.history[:50]
        save_history(self.history)
        self.src_box['values'] = self.history

    def remove_history(self, src):
        src = src.strip()
        if not src or src == '(剪贴板内容)':
            return
        self.history = [x for x in self.history if x != src]
        save_history(self.history)
        self.src_box['values'] = self.history

    def _listbox(self, parent):
        f = ttk.Frame(parent)
        f.pack(fill='both', expand=True)
        sb = ttk.Scrollbar(f, orient='vertical')
        lb = tk.Listbox(f, yscrollcommand=sb.set, exportselection=False,
                        activestyle='none')
        sb.config(command=lb.yview)
        lb.pack(side='left', fill='both', expand=True)
        sb.pack(side='right', fill='y')
        return lb

    def _build(self):
        # 全部控件收进一个容器；空状态时整体隐藏，只显示中英文说明
        self.content = ttk.Frame(self.root)
        self.hint = tk.Label(
            self.root,
            text='请通过粘贴(Ctrl-V)直播源m3u链接或文件地址。\n\n'
                 'Please paste (Ctrl-V) an m3u playlist URL or a local file path.',
            wraplength=MIN_W - 40, justify='center',
            foreground='#2B2F37', font=('Microsoft YaHei UI', 10),
            padx=16, pady=24)
        top = ttk.Frame(self.content, padding=(4, 4, 4, 2))
        top.pack(fill='x')
        self.src_box = ttk.Combobox(top, textvariable=self.src, width=12,
                                    values=self.history)
        self.src_box.pack(side='left', fill='x', expand=True, padx=(0, 4))
        ttk.Button(top, text='加载', command=self.load, width=5).pack(side='left', padx=(0, 4))
        self.btn_cat = ttk.Button(top, text='类别', command=self.toggle_cat, width=5)
        self.btn_cat.pack(side='left', padx=(0, 4))
        self.btn_console = ttk.Button(top, text='日志', command=self.toggle_console, width=5)
        self.btn_console.pack(side='left')
        ttk.Label(self.content, textvariable=self.status, foreground='#555').pack(fill='x', padx=6)

        self.pane = ttk.PanedWindow(self.content, orient='horizontal')
        self.pane.pack(fill='both', expand=True, padx=4, pady=4)
        self.left, self.right = ttk.Frame(self.pane), ttk.Frame(self.pane)
        self.pane.add(self.left, weight=1)
        self.pane.add(self.right, weight=3)
        ttk.Label(self.left, text='类别').pack(fill='x')
        ttk.Label(self.right, text='频道').pack(fill='x')
        self.cat = self._listbox(self.left)
        self.chan = self._listbox(self.right)
        self.cat.bind('<<ListboxSelect>>', self.on_cat)
        self.chan.bind('<<ListboxSelect>>', self.on_chan)
        self.chan_menu = tk.Menu(self.root, tearoff=0)
        self.chan_menu.add_command(label='复制播放地址', command=self.copy_url)
        self.chan.bind('<Button-3>', self.on_chan_right)

        bottom = ttk.Frame(self.content, padding=4)
        bottom.pack(fill='x')
        ttk.Label(bottom, text='mpv:').pack(side='left')
        ttk.Entry(bottom, textvariable=self.mpv, width=12).pack(side='left', padx=4, fill='x', expand=True)

        # 控制台面板（默认隐藏）：反盗链参数 + mpv 播放输出，纵向排列避免撑宽窗口
        self.console = ttk.Frame(self.content)
        cfg = ttk.Frame(self.console, padding=(4, 0, 4, 4))
        cfg.pack(fill='x')
        r1 = ttk.Frame(cfg)
        r1.pack(fill='x')
        ttk.Label(r1, text='UA:').pack(side='left')
        ttk.Entry(r1, textvariable=self.ua, width=12).pack(side='left', padx=(4, 0), fill='x', expand=True)
        r2 = ttk.Frame(cfg)
        r2.pack(fill='x')
        ttk.Label(r2, text='Referer:').pack(side='left')
        ttk.Entry(r2, textvariable=self.ref, width=12).pack(side='left', padx=(4, 0), fill='x', expand=True)
        r3 = ttk.Frame(cfg)
        r3.pack(fill='x')
        ttk.Checkbutton(r3, text='显示字幕', variable=self.sub_on).pack(side='left')
        ttk.Label(r3, text='字幕轨:').pack(side='left', padx=(8, 0))
        ttk.Entry(r3, textvariable=self.sid, width=5).pack(side='left', padx=(4, 0))
        lf = ttk.Frame(self.console, padding=(4, 0, 4, 4))
        lf.pack(fill='both', expand=True)
        self.log = tk.Text(lf, height=8, wrap='word')
        sb = ttk.Scrollbar(lf, orient='vertical', command=self.log.yview)
        self.log.config(yscrollcommand=sb.set)
        self.log.pack(side='left', fill='both', expand=True)
        sb.pack(side='right', fill='y')

    def _apply_empty_state(self):
        """无节目单时隐藏全部控件，仅显示中英文说明"""
        if self.channels:
            self.hint.pack_forget()
            self.content.pack(fill='both', expand=True)
        else:
            self.content.pack_forget()
            self.hint.pack(fill='both', expand=True)

    def _on_configure(self, event=None):
        # 用户手动拖窄/拉宽后记住宽度，后续切换类别不再弹回自动宽度
        if event is None or event.widget is not self.root:
            return
        w = event.width
        if self.auto_width and abs(w - self.auto_width) > 2 and w != self.user_width:
            self.user_width = w
            self.apply_filter()

    def _fit(self):
        """限制窗口宽度并按列表文本截断显示，完整名称在状态栏/播放时可见"""
        f = tkfont.Font(root=self.root, font=self.chan.cget('font'))
        def natural_px(items):
            return max((f.measure(str(s)) for s in items), default=0) + 28
        gp = natural_px(self.groups) if self.show_cat.get() else 0
        cp = natural_px([c['name'] for c in self.visible])
        total = self.user_width or max(MIN_W, min(gp + cp + 32, MAX_W, self.root.winfo_screenwidth() - 20))
        self.auto_width = total
        space = total - 20
        cat_px = max(70, min(140, space // 3)) if self.show_cat.get() else 70
        chan_px = space - cat_px
        unit = max(1, f.measure('0'))
        def cut(s, limit):
            s = str(s)
            if f.measure(s) <= limit:
                return s
            out = ''
            for ch in s:
                if f.measure(out + ch) > limit - 10:
                    break
                out += ch
            return out + '…'
        self.cat.config(width=max(6, int(cat_px // unit) - 1))
        self.chan.config(width=max(6, int(chan_px // unit) - 1))
        self.cat_labels = [cut(g, cat_px) for g in self.groups]
        self.chan_labels = [cut(c['name'], chan_px) for c in self.visible]
        self.root.geometry('%dx%d+0+0' % (total, self.root.winfo_screenheight()))

    def paste(self, event=None):
        try:
            text = self.root.clipboard_get().strip()
        except tk.TclError:
            return 'break'
        if not text:
            return 'break'
        if '#EXTM3U' in text.upper():
            self.src.set('(剪贴板内容)')
            self.render(parse_m3u(text))
        else:
            self.src.set(next((ln.strip() for ln in text.splitlines() if ln.strip()), ''))
            self.load()
        return 'break'

    def load(self):
        s = self.src.get().strip()
        if not s:
            return
        try:
            text, base = read_source(s)
        except Exception as e:
            messagebox.showerror('加载失败', str(e))
            self.remove_history(s)
            return
        channels = parse_m3u(text, base)
        self.base_url = base if base and URL_RE.match(base) else ''
        # 默认 Referer 取播放列表站点根，可在控制台里改
        if self.base_url:
            p = urlsplit(self.base_url)
            self.ref.set('%s://%s/' % (p.scheme, p.netloc))
        else:
            self.ref.set('')
        self.render(channels)
        if channels:
            self.add_history(s)
        else:
            self.remove_history(s)
            messagebox.showwarning('解析失败', '未解析出任何频道，已从历史地址中移除')

    def render(self, channels):
        self.channels = channels
        self.groups = {}
        for c in channels:
            self.groups.setdefault(c['group'], []).append(c)
        self._apply_empty_state()
        self.apply_filter()
        self.status.set('共 %d 个频道 / %d 个类别' % (len(channels), len(self.groups)))

    def apply_filter(self):
        if self._updating:
            return
        self._updating = True
        try:
            sel = self.cat.curselection()
            idx = sel[0] if sel and sel[0] < len(self.groups) else 0
            if self.show_cat.get():
                g = list(self.groups)[idx] if self.groups else None
                self.visible = self.groups.get(g, [])
            else:
                self.visible = self.channels
            self._fit()
            self.cat.delete(0, 'end')
            for lab in self.cat_labels:
                self.cat.insert('end', lab)
            if self.show_cat.get() and self.cat.size():
                self.cat.selection_set(min(idx, self.cat.size() - 1))
            self.chan.delete(0, 'end')
            for lab in self.chan_labels:
                self.chan.insert('end', lab)
            self.chan.selection_clear(0, 'end')
        finally:
            self._updating = False

    def toggle_cat(self):
        if self.show_cat.get():
            self.pane.forget(self.left)
            self.btn_cat.config(text='全频')
            self.show_cat.set(False)
        else:
            self.pane.insert(0, self.left, weight=1)
            self.btn_cat.config(text='类别')
            self.show_cat.set(True)
        self.apply_filter()

    def toggle_console(self):
        self.console_on = not self.console_on
        if self.console_on:
            self.console.pack(fill='both', expand=False)
            self.btn_console.config(text='收起')
        else:
            self.console.pack_forget()
            self.btn_console.config(text='日志')
        self.apply_filter()

    def on_cat(self, event=None):
        if self.show_cat.get() and not self._updating:
            self.apply_filter()

    def on_chan(self, event=None):
        sel = self.chan.curselection()
        if sel and sel[0] < len(self.visible):
            self.play(self.visible[sel[0]])

    def on_chan_right(self, event):
        i = self.chan.nearest(event.y)
        if i < 0 or i >= len(self.visible):
            return
        self._ctx_index = i
        try:
            self.chan_menu.tk_popup(event.x_root, event.y_root)
        finally:
            self.chan_menu.grab_release()

    def copy_url(self):
        i = getattr(self, '_ctx_index', -1)
        if i < 0 or i >= len(self.visible):
            return
        url = self.visible[i]['url']
        self.root.clipboard_clear()
        self.root.clipboard_append(url)
        self.status.set('已复制播放地址')

    def _read_output(self, out, q):
        try:
            for line in iter(out.readline, ''):
                q.put(line)
        except Exception:
            pass
        finally:
            try:
                out.close()
            except Exception:
                pass
            q.put(None)

    def _drain(self, q):
        if q is not self.q:
            return
        try:
            while True:
                line = q.get_nowait()
                if line is None:
                    return
                if self.console_on:
                    self.log.insert('end', line)
                    self.log.see('end')
                    if int(self.log.index('end-1c').split('.')[0]) > 500:
                        self.log.delete('1.0', '100.0')
        except queue.Empty:
            pass
        try:
            self.root.after(120, lambda: self._drain(q))
        except tk.TclError:
            pass

    def play(self, ch):
        if not ch.get('url'):
            messagebox.showwarning('无法播放', '该频道没有有效地址')
            return
        if self.proc and self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                self.proc.kill()
        exe = self.mpv.get().strip().strip('"') or 'mpv'
        ua = self.ua.get().strip() or DEFAULT_UA
        ref = self.ref.get().strip()
        sid = self.sid.get().strip() or 'no'
        cmd = [exe] + SUB_ARGS + ['--sid=' + sid,
                                  '--sub-visibility=' + ('yes' if self.sub_on.get() else 'no'),
                                  '--user-agent=' + ua]
        if ref:
            cmd.append('--referrer=' + ref)
            p = urlsplit(ref)
            if p.scheme.startswith('http'):
                cmd.append('--http-header-fields=Origin: %s://%s' % (p.scheme, p.netloc))
        cmd.append(ch['url'])
        
        # 显示控制台窗口并打印启动命令
        _show_console()
        print('=== mpv 启动命令 ===')
        print(' '.join(cmd))
        print('======================')
        
        if self.console_on:
            self.log.delete('1.0', 'end')
        q = queue.Queue()
        self.q = q
        try:
            # 不捕获 stdout/stderr，让 mpv 直接输出到控制台窗口
            # 这样用户能在控制台看到启动命令和 mpv 的实时日志
            self.proc = subprocess.Popen(cmd)
            self.status.set('正在播放: %s%s' % (ch['name'], ' (字幕已开启)' if self.sub_on.get() else ''))
            
            # 播放开始后短暂延迟关闭控制台窗口
            self.root.after(3000, _hide_console)
        except Exception as e:
            _hide_console()
            messagebox.showerror('播放失败', str(e))

    def close(self):
        if self.proc and self.proc.poll() is None:
            self.proc.terminate()
        self.root.destroy()


if __name__ == '__main__':
    app = App(tk.Tk())
    app.root.mainloop()
