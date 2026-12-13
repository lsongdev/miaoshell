export const boards = {
  xiaomiao: { name: '小喵掌机', chip: 'ESP32' },
  folotoy: { name: 'FoloToy', chip: 'ESP32-C3' },
  matrixbit: { name: 'Matrix:bit', chip: 'ESP32' },
  'm5stick-c': { name: 'M5StickC（原版）', chip: 'ESP32' },
  'm5stack-core': { name: 'M5Stack Core（ESP32）', chip: 'ESP32' },
};
const layouts = {
  ESP32: { id: 0, size: 0x140000, sha: '148b959cbff1c38aa8e1d5c0ba9d612c54997b945e56a63f41223eef650653a1' },
  'ESP32-C3': { id: 5, size: 0x300000, sha: 'b8e2928b231a1557a30e42502492024a5224a468b05f2d56645e193de9e4fb8a' },
};
export const appOffset = 0x10000;
export const sha256 = async bytes => Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)), x => x.toString(16).padStart(2, '0')).join('');

export function parseCatalog(value) {
  if (!/^nightly-\d{8}-[a-f\d]{7}$/.test(value?.tag)) throw Error('固件版本信息无效');
  const date = value.tag.split('-')[1];
  if (!value.assets || Object.keys(value.assets).length !== Object.keys(boards).length) throw Error('固件列表不完整');
  for (const [id, { chip }] of Object.entries(boards)) {
    const asset = value.assets[id];
    if (asset?.name !== `miaoshell-${id}-${date}.bin` || !/^[a-f\d]{64}$/.test(asset.sha256)
      || !Number.isInteger(asset.size) || asset.size < 24 || asset.size > layouts[chip].size) {
      throw Error('固件列表校验失败');
    }
  }
  return value;
}

export async function checkImage(bytes, board, asset) {
  const layout = layouts[board.chip];
  if (bytes.length < 24 || bytes.length > layout.size || bytes[0] !== 0xe9 ||
    new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint16(12, true) !== layout.id) {
    throw Error('固件不是该芯片支持的应用镜像，已停止写入。');
  }
  if (bytes.length !== asset.size || await sha256(bytes) !== asset.sha256) {
    throw Error('固件下载校验失败，已停止写入。');
  }
}

export async function checkDevice(loader, board) {
  if (loader.chip.CHIP_NAME !== board.chip) throw Error(`检测到 ${loader.chip.CHIP_NAME}，所选型号需要 ${board.chip}，已停止写入。`);
  const partition = await loader.readFlash(0x8000, 0xc00);
  if (partition.length !== 0xc00 || await sha256(partition) !== layouts[board.chip].sha) {
    throw Error('设备分区与当前固件不匹配。首次安装或不同分区请用 PlatformIO，不会写入。');
  }
  if (board.chip === 'ESP32') {
    // Only accept the known serial-install OTA selector, or fully erased OTA
    // metadata (bootloader defaults to app0). Never change the selector.
    const boot = await loader.readFlash(0xe000, 0x2000);
    const initial = 'f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0';
    if (boot.length !== 0x2000 || (!boot.every(x => x === 0xff) && await sha256(boot) !== initial)) {
      throw Error('设备的启动槽位与串口安装默认值不同。为避免刷到未启用的分区，请用 PlatformIO。');
    }
  }
}
