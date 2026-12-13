import { html, render, useEffect, useRef, useState } from 'https://lsong.org/scripts/react/index.js';
import { appOffset, boards, checkDevice, checkImage, parseCatalog } from './firmware.mjs';

const repo = 'https://github.com/lsongdev/miaoshell';
const catalogUrl = new URL('../firmware/', import.meta.url);
const available = window.isSecureContext && !!navigator.serial;

function App() {
  const [id, setId] = useState('');
  const [release, setRelease] = useState(null);
  const [catalogError, setCatalogError] = useState('');
  const [status, setStatus] = useState({ kind: 'idle' });
  const busy = status.kind === 'busy';
  const flashing = useRef(false);
  const board = boards[id];
  const asset = release?.assets[id];

  async function load() {
    setCatalogError('');
    try {
      const response = await fetch(new URL('index.json', catalogUrl), { cache: 'no-cache', signal: AbortSignal.timeout(12000) });
      if (!response.ok) throw Error('catalog');
      setRelease(parseCatalog(await response.json()));
    } catch {
      setCatalogError('暂时读不到固件列表。请重试，或前往 GitHub Releases。');
    }
  }
  useEffect(() => { void load(); }, []);

  async function flash() {
    if (flashing.current || !available || !asset || !board) return;
    flashing.current = true;
    let transport, loader, port;
    let wrote = false;
    let verified = false;
    setStatus({ kind: 'busy', text: '请选择设备的 USB 串口。' });
    try {
      // Request within the click handler, before any network await.
      port = await navigator.serial.requestPort();
      setStatus({ kind: 'busy', text: '正在下载并校验固件…' });
      const response = await fetch(new URL(asset.name, catalogUrl), { signal: AbortSignal.timeout(45000) });
      if (!response.ok) throw Error('固件下载失败，请重试。');
      const bytes = new Uint8Array(await response.arrayBuffer());
      await checkImage(bytes, board, asset);
      const [{ ESPLoader, Transport }, { default: CryptoJS }] = await Promise.all([
        import('https://cdn.jsdelivr.net/npm/esptool-js@0.5.7/bundle.js'),
        import('https://cdn.jsdelivr.net/npm/crypto-js@4.2.0/+esm'),
      ]);
      transport = new Transport(port, false);
      setStatus({ kind: 'busy', text: '正在检查芯片和设备分区…' });
      loader = new ESPLoader({ transport, baudrate: 115200, terminal: { clean() {}, write() {}, writeLine() {} } });
      await loader.main();
      await checkDevice(loader, board);
      setStatus({ kind: 'busy', text: '正在写入，请勿拔线。', percent: 0 });
      let data = '';
      for (let i = 0; i < bytes.length; i += 8192) data += String.fromCharCode(...bytes.subarray(i, i + 8192));
      wrote = true;
      await loader.writeFlash({
        fileArray: [{ data, address: appOffset }], flashSize: 'keep', flashMode: 'keep',
        flashFreq: 'keep', eraseAll: false, compress: true,
        calculateMD5Hash: input => CryptoJS.MD5(CryptoJS.enc.Latin1.parse(input)).toString(),
        reportProgress: (_, written, total) => setStatus({
          kind: 'busy', text: written >= total ? '正在校验写入…' : '正在写入，请勿拔线。',
          percent: Math.round(100 * written / total),
        }),
      });
      verified = true;
      await loader.after('hard_reset');
      setStatus({ kind: 'success', text: '固件已写入并校验，设备正在重启。', percent: 100 });
    } catch (error) {
      const detail = error?.message || '发生未知错误';
      if (!port && error?.name === 'NotFoundError') {
        setStatus({ kind: 'idle', text: '已取消选择串口，未写入。' });
      } else if (verified) {
        setStatus({ kind: 'success', text: '固件已写入并校验，请手动重启设备。', percent: 100 });
      } else {
        if (!wrote && loader?.chip) await loader.after('hard_reset').catch(() => {});
        setStatus({ kind: 'error', text: wrote
          ? `写入未完成：${detail}。请保持 USB 连接后重试。`
          : `未写入：${detail}。如无法连接，可关闭串口监视器并确认设备已进入刷机模式。` });
      }
    } finally {
      if (transport) await transport.disconnect().catch(() => {});
      flashing.current = false;
    }
  }

  return html`
    <header class="top">
      <a class="wordmark" href="./"><span class="mark" aria-hidden="true">M</span> MiaoShell</a>
      <nav aria-label="项目导航"><a href="${repo}">源码 ↗</a><a href="${repo}/releases">Releases ↗</a></nav>
    </header>
    <section class="hero">
      <div><p class="eyebrow">ESP32 · 小屏应用平台</p>
      <h1>小屏幕，<br />有自己的桌面。</h1>
      <p>MiaoShell 让按键设备运行 Wi-Fi 工具、传感器、时钟和小游戏。</p>
      <a href="#flash" class="button primary">升级设备 ↓</a></div>
      <div class="device" aria-hidden="true"><div class="screen"><small>MIAOSHELL</small><div>‹ ◈ ›</div><small>Wi-Fi &nbsp; · &nbsp; Clock</small></div><div class="keys">✚ <span>• •</span></div></div>
    </section>
    <section id="flash" class="flasher" aria-labelledby="flash-title">
      <div class="section-head"><div><p class="eyebrow">FIRMWARE UPDATE</p><h2 id="flash-title">网页刷机</h2></div>
        ${release && html`<a class="version" href="${repo}/releases/tag/${release.tag}">${release.tag} ↗</a>`}</div>
      <p>给已安装 MiaoShell 的设备升级。只写应用分区，不擦除整片 Flash；空白设备首次安装请使用 <a href="${repo}#构建与烧录">PlatformIO</a>。</p>
      <label for="board">选择设备型号</label>
      <select id="board" class="select" value=${id} disabled=${busy} onChange=${event => { setId(event.currentTarget.value); setStatus({ kind: 'idle' }); }}>
        <option value="">请选择你的设备</option>
        ${Object.entries(boards).map(([key, value]) => html`<option key=${key} value=${key}>${value.name} · ${value.chip}</option>`)}
      </select>
      <p class="hint">同一芯片可对应多个型号，网页无法辨别外壳或板型，请核对设备名称。</p>
      <div class="actions">
        <button class="button primary" type="button" disabled=${!asset || !available || busy} onClick=${flash}>${busy ? '刷机进行中…' : '连接并升级'}</button>
        ${asset && html`<a href="${new URL(asset.name, catalogUrl).href}" download>${'下载 .bin · ' + (asset.size / 1048576).toFixed(2) + ' MiB'}</a>`}
      </div>
      ${!available && html`<p class="hint">网页刷机请在电脑上用 Chrome 或 Edge 打开本站的 HTTPS 地址。手机仍可下载固件。</p>`}
      ${catalogError && html`<p class="hint" role="alert">${catalogError} <button class="button" type="button" onClick=${load}>重试</button></p>`}
      ${status.text && html`<p class=${'status ' + status.kind} role="status">${status.text}</p>`}
      ${status.percent != null && html`<progress aria-label="固件写入进度" max="100" value=${status.percent}></progress>`}
    </section>
    <footer>USB 数据线 · 固件来源：<a href="${repo}/releases">MiaoShell Releases</a></footer>
  `;
}
render(html`<${App} />`, document.getElementById('app'));
