"""
Live LiDAR point cloud + obstacle status for the OpenField LiDAR board.
OpenField (Team 101) - Landon Kuhman

Data source (230400 baud):
  - The LiDAR board running LiDAR_Board_LK firmware: plug the Curiosity Nano's
    USB into the PC and use its "Curiosity Virtual COM Port". The plot then also
    shows the detection cone, the range, and the value sent to the MASTER board.
  - The LiDAR's own USB adapter board also works (point cloud only).

    pip install pyserial matplotlib numpy
    python lidar_view.py            (finds the Curiosity Nano automatically)
    python lidar_view.py COM5       (or give the COM port)

Close any serial terminal (Tera Term, PuTTY, MPLAB Data Visualizer) that has
the port open first. Close the window or press Ctrl+C to stop.
"""
import sys
import threading
import time

import numpy as np
import serial
from serial.tools import list_ports
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation

BAUD = 230400
PKT_LEN = 47                 # D500 packet: 54 2C ... CRC
STATUS_LEN = 30              # board status frame (firmware v2): A5 5A ... CRC
MAX_RANGE_MM = 3000          # plot radius; change to zoom in/out
MIN_INTENSITY = 0            # raise (e.g. 100) to hide weak/noisy returns

# CRC-8, polynomial 0x4D, init 0 (LDRobot protocol; the board uses it for status frames too)
CRC_TABLE = []
for i in range(256):
    c = i
    for _ in range(8):
        c = ((c << 1) ^ 0x4D) & 0xFF if c & 0x80 else (c << 1) & 0xFF
    CRC_TABLE.append(c)


def crc8(data):
    c = 0
    for b in data:
        c = CRC_TABLE[c ^ b]
    return c


def parse_lidar(p):
    """Return (speed_dps, [(angle_deg, dist_mm, intensity), ...]) or None."""
    if crc8(p[:46]) != p[46]:
        return None
    speed = p[2] | (p[3] << 8)
    start = (p[4] | (p[5] << 8)) / 100.0
    end = (p[42] | (p[43] << 8)) / 100.0
    if end < start:
        end += 360.0
    step = (end - start) / 11.0
    pts = []
    for i in range(12):
        o = 6 + 3 * i
        pts.append(((start + step * i) % 360.0, p[o] | (p[o + 1] << 8), p[o + 2]))
    return speed, pts


def parse_status(p):
    """Status frame from the board firmware, or None."""
    if crc8(p[:STATUS_LEN - 1]) != p[STATUS_LEN - 1]:
        return None
    f = p[2]
    front = p[6] | (p[7] << 8)
    return {
        "sent": f & 1,                       # 1 = board is reporting an obstacle to the MASTER
        "lidar_obstacle": bool(f & 2),
        "lidar_ok": bool(f & 4),
        "test": bool(f & 8),
        "stop": bool(f & 16),
        "range_mm": p[3] | (p[4] << 8),
        "cone_deg": p[5],
        "front_min_mm": None if front == 0xFFFF else front,
        "front_offset_deg": (p[8] | (p[9] << 8)) / 100.0,
        "hits": p[10],
        "time": time.time(),
    }


class Reader(threading.Thread):
    """Reads the serial port in the background and keeps the latest full scan."""

    def __init__(self, port):
        super().__init__(daemon=True)
        self.ser = serial.Serial(port, BAUD, timeout=0.1)
        self.lock = threading.Lock()
        self.scan = []
        self.current = []
        self.last_angle = 0.0
        self.speed = 0
        self.good = 0
        self.bad = 0
        self.status = None

    def run(self):
        buf = bytearray()
        while True:
            buf += self.ser.read(512)
            while True:
                hits = [i for i in (buf.find(b"\x54\x2c"), buf.find(b"\xa5\x5a")) if i >= 0]
                if not hits:
                    del buf[:-1]
                    break
                i = min(hits)
                is_lidar = buf[i] == 0x54
                need = PKT_LEN if is_lidar else STATUS_LEN
                if len(buf) - i < need:
                    del buf[:i]
                    break
                chunk = bytes(buf[i:i + need])
                res = parse_lidar(chunk) if is_lidar else parse_status(chunk)
                if res is None:
                    if is_lidar:
                        self.bad += 1
                    del buf[:i + 1]          # false header, keep searching
                    continue
                del buf[:i + need]
                if not is_lidar:
                    with self.lock:
                        self.status = res
                    continue
                self.good += 1
                speed, pts = res
                for ang, dist, inten in pts:
                    if ang < self.last_angle - 180:      # wrapped past 0 deg: scan done
                        with self.lock:
                            self.scan = self.current
                            self.speed = speed
                        self.current = []
                    self.last_angle = ang
                    if dist > 0 and inten >= MIN_INTENSITY:
                        self.current.append((ang, dist, inten))


def find_port():
    ports = list(list_ports.comports())
    for p in ports:
        text = f"{p.description} {p.manufacturer or ''}".lower()
        if p.vid == 0x03EB or "curiosity" in text or "nedbg" in text or "microchip" in text:
            return p.device                  # 0x03EB = Microchip (Atmel) USB vendor ID
    print("Could not find a Curiosity Nano. Ports found:")
    for p in ports:
        print(f"  {p.device}: {p.description}")
    print("Run again with the port, e.g.  python lidar_view.py COM5")
    sys.exit(1)


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else find_port()
    print(f"Opening {port} at {BAUD} baud")
    rd = Reader(port)
    rd.start()

    fig = plt.figure(figsize=(8, 8.5))
    ax = fig.add_subplot(projection="polar")
    ax.set_theta_zero_location("N")       # robot front at the top
    ax.set_theta_direction(-1)            # clockwise, like the LiDAR
    ax.set_rlim(0, MAX_RANGE_MM)
    sc = ax.scatter([], [], s=5, c=[], cmap="viridis", vmin=0, vmax=255)
    hot = ax.scatter([], [], s=14, c="red")          # points that count as an obstacle
    title = ax.set_title("waiting for data...", pad=18)
    banner = fig.text(0.5, 0.02, "", ha="center", fontsize=18, fontweight="bold")
    cone = {"patch": None, "key": None}

    def update(_):
        with rd.lock:
            scan = list(rd.scan)
            speed = rd.speed
            st = rd.status
        live = st is not None and time.time() - st["time"] < 1.0
        offset = st["front_offset_deg"] if live else 0.0

        # detection cone (front +/- cone, out to the range)
        key = (st["cone_deg"], st["range_mm"]) if live else None
        if key != cone["key"]:
            if cone["patch"] is not None:
                cone["patch"].remove()
                cone["patch"] = None
            if key:
                half = np.radians(key[0])
                th = np.concatenate([[0], np.linspace(-half, half, 40), [0]])
                r = np.concatenate([[0], np.full(40, key[1]), [0]])
                cone["patch"] = ax.fill(th, r, color="orange", alpha=0.15, zorder=0)[0]
            cone["key"] = key

        if scan:
            a = np.array([(p[0] - offset) % 360.0 for p in scan])
            d = np.array([p[1] for p in scan])
            inten = np.array([p[2] for p in scan])
            if live:
                rel = np.minimum(a, 360.0 - a)
                mask = (rel <= st["cone_deg"]) & (d < st["range_mm"])
            else:
                mask = np.zeros(len(a), dtype=bool)
            sc.set_offsets(np.column_stack([np.radians(a[~mask]), d[~mask]]))
            sc.set_array(inten[~mask])
            hot.set_offsets(np.column_stack([np.radians(a[mask]), d[mask]]) if mask.any()
                            else np.empty((0, 2)))

        title.set_text(f"D500 point cloud  |  {speed / 360:.1f} Hz  |  {len(scan)} points  |  "
                       f"good {rd.good}, CRC errors {rd.bad}")
        if not live:
            banner.set_text("no status from the board (LiDAR adapter, or old firmware)")
            banner.set_color("gray")
        else:
            near = st["front_min_mm"]
            near_txt = f"closest in front {near} mm" if near is not None else "nothing in front"
            extra = " [TEST - button held]" if st["test"] else " [STOP latched]" if st["stop"] else ""
            if not st["lidar_ok"]:
                banner.set_text("NO LIDAR DATA  ->  MASTER gets 1 (fail-safe)")
                banner.set_color("red")
            elif st["sent"]:
                banner.set_text(f"OBSTACLE  ->  MASTER gets 1{extra}\n"
                                f"range {st['range_mm']} mm, {near_txt}")
                banner.set_color("red")
            else:
                banner.set_text(f"CLEAR  ->  MASTER gets 0\nrange {st['range_mm']} mm, {near_txt}")
                banner.set_color("green")
        return sc, hot, title, banner

    _anim = FuncAnimation(fig, update, interval=100, cache_frame_data=False)
    plt.show()


if __name__ == "__main__":
    main()
