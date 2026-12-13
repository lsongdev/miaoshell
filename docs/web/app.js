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

  const date = release?.tag.split('-')[1].replace(/^(\d{4})(\d{2})(\d{2})$/, '$1.$2.$3');

  return html`
    <header class="masthead">
      <a class="brand" href="./">
        <svg aria-hidden="true" width="30" height="30" viewBox="0 0 32 32"><rect width="32" height="32" rx="8" fill="currentColor"/><path d="m8 23 1-13 7 6 7-6 1 13M13 21h.1m6 0h.1" fill="none" stroke="white" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"/></svg>
        <span>MiaoShell</span>
      </a>
      <nav aria-label="项目导航"><a href="${repo}">GitHub <span aria-hidden="true">↗</span></a></nav>
    </header>

    <section class="intro" aria-labelledby="title">
      <p class="eyebrow"><span></span> ESP32 固件中心</p>
      <h1 id="title">给小屏设备刷个新版本。</h1>
      <p class="intro-copy">MiaoShell 为按键设备提供桌面、联网工具、时钟和小游戏。</p>
    </section>

    <section class="flasher" aria-labelledby="flash-title">
      <div class="flash-main">
        <div class="flash-heading">
          <h2 id="flash-title">网页刷机</h2>
          ${release && html`<a class="release" href="${repo}/releases/tag/${release.tag}" title="${release.tag}">${date} <span aria-hidden="true">↗</span></a>`}
        </div>
        <p class="lead">选择设备型号，升级已安装的 MiaoShell。</p>
        <label for="board">设备型号</label>
        <select id="board" class="select" value=${id} disabled=${busy} onChange=${event => { setId(event.currentTarget.value); setStatus({ kind: 'idle' }); }}>
          <option value="">请选择你的设备</option>
          ${Object.entries(boards).map(([key, value]) => html`<option key=${key} value=${key}>${value.name} · ${value.chip}</option>`)}
        </select>
        <div class="actions">
          ${available && html`<button class="button flash-action" type="button" disabled=${!asset || busy} onClick=${flash}>${busy ? '刷机进行中…' : '连接并升级'}</button>`}
          ${asset
            ? html`<a class=${available ? 'download' : 'button flash-action'} href="${new URL(asset.name, catalogUrl).href}" download>${'下载 .bin · ' + (asset.size / 1048576).toFixed(2) + ' MiB'}</a>`
            : available
              ? html`<span class="download-hint">选好型号即可下载</span>`
              : html`<button class="button flash-action" type="button" disabled>下载固件</button>`}
        </div>
        ${!available && html`<p class="hint">这个浏览器不能刷机。可先下载固件，或在电脑上用 Chrome / Edge 打开。</p>`}
        ${catalogError && html`<p class="hint" role="alert">${catalogError} <button class="button" type="button" onClick=${load}>重试</button></p>`}
        ${status.text && html`<p class=${'status ' + status.kind} role="status">${status.text}</p>`}
        ${status.percent != null && html`<progress aria-label="固件写入进度" max="100" value=${status.percent}></progress>`}
      </div>

      <aside class="flash-guide" aria-labelledby="guide-title">
        <h3 id="guide-title">刷机前</h3>
        <ol>
          <li><span>01</span>核对板型，同款芯片不代表同一款板。</li>
          <li><span>02</span>用 USB 数据线连接，写入时不要拔线。</li>
        </ol>
        <p>仅更新应用分区，不整片擦除。空白设备请用 <a href="${repo}#构建与烧录">PlatformIO</a> 首次安装。</p>
      </aside>
    </section>

    <footer><span>MiaoShell · ESP32</span><a href="${repo}/releases">查看所有版本 ↗</a></footer>
  `;
}
const root = document.getElementById('app');
root.replaceChildren();
render(html`<${App} />`, root);
