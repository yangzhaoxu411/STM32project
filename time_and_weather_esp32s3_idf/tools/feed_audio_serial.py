import argparse
import subprocess
import sys
import time
from pathlib import Path

import serial


def iter_pcm16le_chunks(input_path: Path, chunk_samples: int, ffmpeg_bin: str):
    command = [
        ffmpeg_bin,
        "-v",
        "error",
        "-i",
        str(input_path),
        "-f",
        "s16le",
        "-ac",
        "1",
        "-ar",
        "16000",
        "pipe:1",
    ]
    process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert process.stdout is not None
    try:
      chunk_bytes = chunk_samples * 2
      while True:
          payload = process.stdout.read(chunk_bytes)
          if not payload:
              break
          if len(payload) % 2 != 0:
              payload = payload[:-1]
          if payload:
              yield payload
    finally:
      stdout, stderr = process.communicate(timeout=5)
      if process.returncode not in (0, None):
          raise RuntimeError(f"ffmpeg failed: {stderr.decode(errors='ignore')}")


def read_available_lines(port: serial.Serial, duration_s: float):
    deadline = time.monotonic() + duration_s
    buffer = b""
    while time.monotonic() < deadline:
        chunk = port.read(port.in_waiting or 1)
        if not chunk:
            time.sleep(0.01)
            continue
        buffer += chunk
        while b"\n" in buffer:
            line, buffer = buffer.split(b"\n", 1)
            text = line.decode("utf-8", errors="ignore").strip()
            if text:
                print(text)
    if buffer.strip():
        print(buffer.decode("utf-8", errors="ignore").strip())


def send_line(port: serial.Serial, line: str, readback_s: float = 0.08):
    port.write((line + "\n").encode("utf-8"))
    port.flush()
    if readback_s > 0:
        read_available_lines(port, readback_s)


def main():
    parser = argparse.ArgumentParser(description="Feed mono PCM16 audio into the board over UART.")
    parser.add_argument("input", type=Path, help="Input audio file (mp3/wav/etc.)")
    parser.add_argument("--port", default="COM20", help="UART port connected to IO9/IO10")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--chunk-samples", type=int, default=320)
    parser.add_argument("--pace-ms", type=float, default=20.0)
    parser.add_argument("--post-ms", type=float, default=3000.0)
    parser.add_argument("--skip-abort", action="store_true")
    parser.add_argument("--skip-debug-mic", action="store_true")
    parser.add_argument("--ffmpeg", default="ffmpeg", help="Path to ffmpeg executable")
    parser.add_argument("--verbose-feed", action="store_true", help="Read per-chunk UART acks while feeding")
    args = parser.parse_args()

    if not args.input.is_file():
        raise FileNotFoundError(args.input)

    with serial.Serial(args.port, args.baud, timeout=0.05, write_timeout=2) as port:
        time.sleep(0.2)
        port.reset_input_buffer()
        port.reset_output_buffer()

        if not args.skip_abort:
            send_line(port, "REQ|AI_ABORT", 0.2)

        first = True
        for payload in iter_pcm16le_chunks(args.input, args.chunk_samples, args.ffmpeg):
            hex_payload = payload.hex().upper()
            frame = (
                f"REQ|AI_DEBUG_FEED_PCM|reset={'1' if first else '0'}|quiet={'0' if args.verbose_feed else '1'}"
                f"|pcm16={hex_payload}"
            )
            send_line(port, frame, 0.02 if args.verbose_feed else 0.0)
            first = False
            time.sleep(args.pace_ms / 1000.0)

        read_available_lines(port, args.post_ms / 1000.0)
        if not args.skip_debug_mic:
            send_line(port, "REQ|AI_DEBUG_MIC", 0.5)


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:  # pragma: no cover - operator-facing script
        print(f"ERROR: {exc}", file=sys.stderr)
        sys.exit(1)
