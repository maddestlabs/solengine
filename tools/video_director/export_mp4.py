#!/usr/bin/env python3
"""
SolEngine 4K/60fps Non-Realtime Video Exporter
Drives solengine.exe --export-video (deterministic fixed-timestep WebGPU offscreen
capture + sample-accurate offline AudioFoleyEngine + ElevenLabs mix) and encodes
the final MP4 via ffmpeg with zero screen-capture generation loss.
"""

import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))
OUT_ROOT = os.path.join(SCRIPT_DIR, "out")
STORYBOARD_ROOT = os.path.join(SCRIPT_DIR, "storyboards")
LOGO_PNG_PATH = os.path.join(REPO_ROOT, "docs", "public", "icon-192.png")


def find_ffmpeg() -> str | None:
    found = shutil.which("ffmpeg")
    if found:
        return found
    local_app = os.environ.get("LOCALAPPDATA", "")
    if local_app:
        winget_link = os.path.join(local_app, "Microsoft", "WinGet", "Links", "ffmpeg.exe")
        if os.path.exists(winget_link):
            return winget_link
        for p in glob.glob(os.path.join(local_app, "Microsoft", "WinGet", "Packages", "Gyan.FFmpeg*", "*", "bin", "ffmpeg.exe")):
            if os.path.exists(p):
                return p
    return None


def detect_best_encoder(ffmpeg_bin: str) -> str:
    """Probe ffmpeg for a working hardware H.264 encoder, falling back to libx264."""
    try:
        out = subprocess.check_output(
            [ffmpeg_bin, "-hide_banner", "-encoders"],
            stderr=subprocess.STDOUT,
            text=True,
            timeout=10,
        )
    except Exception:
        return "x264"

    candidates = [
        ("nvenc", "h264_nvenc"),
        ("amf", "h264_amf"),
        ("qsv", "h264_qsv"),
        ("videotoolbox", "h264_videotoolbox"),
    ]
    for short_name, codec in candidates:
        if codec not in out:
            continue
        # Verify the hardware encoder actually initializes on this GPU/driver
        try:
            probe = subprocess.run(
                [
                    ffmpeg_bin, "-hide_banner", "-loglevel", "error",
                    "-f", "lavfi", "-i", "color=black:s=256x256:d=0.04",
                    "-frames:v", "1", "-c:v", codec, "-f", "null", "-",
                ],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
                timeout=10,
            )
            if probe.returncode == 0:
                return short_name
        except Exception:
            continue
    return "x264"


def resolve_seed(slug: str, explicit_seed: int | None = None) -> int:
    """Resolve deal seed from CLI override, storyboard JSON, or default 2."""
    if explicit_seed is not None:
        return explicit_seed
    storyboard_path = os.path.join(STORYBOARD_ROOT, f"{slug}.json")
    if os.path.exists(storyboard_path):
        try:
            with open(storyboard_path, "r", encoding="utf-8") as f:
                data = json.load(f)
            s = data.get("seed")
            if isinstance(s, int):
                return s
        except Exception:
            pass
    return 2


def resolve_game_name(slug: str, timeline_path: str, explicit_name: str | None = None) -> str:
    """Resolve canonical display name from CLI override, storyboard JSON, timeline header, or slug."""
    if explicit_name and explicit_name.strip():
        return explicit_name.strip()

    storyboard_path = os.path.join(STORYBOARD_ROOT, f"{slug}.json")
    if os.path.exists(storyboard_path):
        try:
            with open(storyboard_path, "r", encoding="utf-8") as f:
                data = json.load(f)
            name = data.get("game_name")
            if isinstance(name, str) and name.strip():
                return name.strip()
        except Exception:
            pass

    if os.path.exists(timeline_path):
        try:
            with open(timeline_path, "r", encoding="utf-8") as f:
                first_line = f.readline().strip()
            m = re.match(r"^#\s*SolEngine Director Timeline for\s+(.+)$", first_line)
            if m and m.group(1).strip():
                return m.group(1).strip()
        except Exception:
            pass

    return slug.replace("_", " ").title()


def resolve_thumb_sec(timeline_path: str, explicit_sec: float | None = None) -> float:
    """Pick a clean post-intro timestamp (after the 4.2s director title card, before highlight_zone)."""
    if explicit_sec is not None:
        return max(0.0, explicit_sec)

    # Opening deal + 4.2s animated title card clears by ~6.5-7.5s; aim for ~8.5s
    # while staying safely before the first zone highlight or gameplay move.
    default_sec = 8.5
    if not os.path.exists(timeline_path):
        return default_sec

    elapsed = 0.0
    first_action_sec = None
    try:
        with open(timeline_path, "r", encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith("#") or not line.startswith("BEAT|"):
                    continue
                parts = line.split("|")
                if len(parts) < 3:
                    continue
                action = parts[1].strip()
                dur = float(parts[2].strip())
                if action != "reset_camera":
                    first_action_sec = elapsed
                    break
                elapsed += dur
    except Exception:
        return default_sec

    if first_action_sec is not None and first_action_sec > 7.0:
        return min(default_sec, max(7.0, first_action_sec - 1.5))
    return default_sec


def _load_bold_font(size: int):
    from PIL import ImageFont

    candidates = [
        r"C:\Windows\Fonts\segoeuib.ttf",
        r"C:\Windows\Fonts\bahnschrift.ttf",
        r"C:\Windows\Fonts\arialbd.ttf",
        r"C:\Windows\Fonts\georgiab.ttf",
        "/System/Library/Fonts/SFNSDisplay-Bold.otf",
        "/System/Library/Fonts/Helvetica.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    ]
    for font_path in candidates:
        if os.path.exists(font_path):
            try:
                return ImageFont.truetype(font_path, size)
            except Exception:
                continue
    return ImageFont.load_default()


def compose_thumbnail_overlay(base_image_path: str, out_jpg_path: str, game_name: str, logo_path: str = LOGO_PNG_PATH) -> None:
    """Composite a centered floating brass-trimmed bottom plaque (logo + game name) onto a 1280x720 frame."""
    from PIL import Image, ImageDraw, ImageFilter

    resampling = getattr(Image, "Resampling", Image).LANCZOS
    base = Image.open(base_image_path).convert("RGBA")
    if base.size != (1280, 720):
        base = base.resize((1280, 720), resampling)

    w, h = base.size
    ss = 2  # 2x supersampling for crisp rounded corners & borders

    # Measure title and auto-scale so plaque stays centered and clears YouTube's bottom-right timestamp badge
    logo_size = 68
    pad_x = 34
    pad_y = 16
    gap = 20
    max_plaque_w = 880  # Leaves >= 200px margin on left & right (well clear of YouTube duration pill)

    font_size = 58
    min_font_size = 36
    dummy_draw = ImageDraw.Draw(Image.new("RGBA", (1, 1)))
    has_logo = os.path.exists(logo_path)

    while True:
        font = _load_bold_font(font_size * ss)
        bbox = dummy_draw.textbbox((0, 0), game_name, font=font)
        text_w = (bbox[2] - bbox[0]) / ss
        text_h = (bbox[3] - bbox[1]) / ss
        content_w = (logo_size + gap if has_logo else 0) + text_w
        plaque_w = content_w + pad_x * 2
        if plaque_w <= max_plaque_w or font_size <= min_font_size:
            break
        font_size -= 2

    plaque_h = max(logo_size, int(round(text_h))) + pad_y * 2
    plaque_w = int(round(plaque_w))
    bottom_margin = 26

    px0 = (w - plaque_w) // 2
    py0 = h - bottom_margin - plaque_h
    px1 = px0 + plaque_w
    py1 = py0 + plaque_h
    radius = 26

    # 1. Soft drop shadow beneath the floating plaque
    shadow_layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    shadow_draw = ImageDraw.Draw(shadow_layer)
    shadow_draw.rounded_rectangle(
        [px0, py0 + 6, px1, py1 + 6],
        radius=radius,
        fill=(0, 0, 0, 150),
    )
    shadow_layer = shadow_layer.filter(ImageFilter.GaussianBlur(radius=14))
    composed = Image.alpha_composite(base, shadow_layer)

    # 2. Supersampled plaque body (85% opacity warm charcoal + subtle brass border + top inner sheen)
    plaque_hi = Image.new("RGBA", (w * ss, h * ss), (0, 0, 0, 0))
    pdraw = ImageDraw.Draw(plaque_hi)

    pdraw.rounded_rectangle(
        [px0 * ss, py0 * ss, px1 * ss, py1 * ss],
        radius=radius * ss,
        fill=(16, 12, 8, 217),  # ~85% opacity warm espresso/charcoal
        outline=(216, 176, 76, 185),  # Warm SolEngine brass border
        width=2 * ss,
    )
    # Subtle inner hairline highlight for depth
    pdraw.rounded_rectangle(
        [(px0 + 2) * ss, (py0 + 2) * ss, (px1 - 2) * ss, (py1 - 2) * ss],
        radius=(radius - 2) * ss,
        outline=(255, 240, 195, 32),
        width=1 * ss,
    )

    # 3. Text drawn at 2x resolution with subtle shadow for crisp anti-aliasing
    text_x = px0 + pad_x + (logo_size + gap if has_logo else 0)
    # Optically center text using its exact glyph bounding box
    bbox = pdraw.textbbox((0, 0), game_name, font=font)
    glyph_w = bbox[2] - bbox[0]
    glyph_h = bbox[3] - bbox[1]
    tx_hi = int(round(text_x * ss - bbox[0]))
    ty_hi = int(round((py0 + plaque_h * 0.5) * ss - (bbox[1] + glyph_h * 0.5)))

    pdraw.text((tx_hi, ty_hi + 2 * ss), game_name, font=font, fill=(0, 0, 0, 165))
    pdraw.text((tx_hi, ty_hi), game_name, font=font, fill=(250, 245, 234, 255))

    plaque_layer = plaque_hi.resize((w, h), resampling)
    composed = Image.alpha_composite(composed, plaque_layer)

    # 4. Crisp SolEngine gear logo (no "SolEngine" wordmark)
    if has_logo:
        logo = Image.open(logo_path).convert("RGBA").resize((logo_size, logo_size), resampling)
        lx = px0 + pad_x
        ly = py0 + (plaque_h - logo_size) // 2
        logo_layer = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        logo_layer.paste(logo, (lx, ly), logo)
        composed = Image.alpha_composite(composed, logo_layer)

    composed.convert("RGB").save(out_jpg_path, format="JPEG", quality=94, subsampling=0)


def generate_thumbnail(
    ffmpeg_bin: str,
    source_path: str,
    thumb_jpg: str,
    thumb_sec: float,
    game_name: str,
    add_overlay: bool = True,
) -> bool:
    """Extract a clean 1280x720 frame (from video or image) and composite the bottom plaque."""
    ext = os.path.splitext(source_path)[1].lower()
    is_image = ext in (".png", ".jpg", ".jpeg", ".bmp", ".webp")

    tmp_png = None
    try:
        if is_image:
            frame_path = source_path
        else:
            fd, tmp_png = tempfile.mkstemp(prefix="sol_thumb_", suffix=".png")
            os.close(fd)
            res = subprocess.run(
                [
                    ffmpeg_bin, "-y", "-loglevel", "error",
                    "-ss", f"{thumb_sec:.2f}", "-i", source_path,
                    "-frames:v", "1", "-update", "1",
                    "-vf", "scale=1280:720:flags=lanczos",
                    tmp_png,
                ],
                cwd=REPO_ROOT,
            )
            if res.returncode != 0 or not os.path.exists(tmp_png) or os.path.getsize(tmp_png) == 0:
                return False
            frame_path = tmp_png

        if add_overlay:
            try:
                compose_thumbnail_overlay(frame_path, thumb_jpg, game_name)
                return os.path.exists(thumb_jpg)
            except ImportError:
                print("Warning: Pillow not installed; saving raw thumbnail without plaque overlay.", file=sys.stderr)

        # Fallback / --no-thumb-overlay: encode directly to JPEG
        res = subprocess.run(
            [
                ffmpeg_bin, "-y", "-loglevel", "error",
                "-i", frame_path,
                "-frames:v", "1", "-update", "1",
                "-vf", "scale=1280:720:flags=lanczos", "-q:v", "2",
                thumb_jpg,
            ],
            cwd=REPO_ROOT,
        )
        return res.returncode == 0 and os.path.exists(thumb_jpg)
    finally:
        if tmp_png and os.path.exists(tmp_png):
            os.remove(tmp_png)


def main() -> int:
    parser = argparse.ArgumentParser(description="Export SolEngine walkthrough to MP4 via ffmpeg")
    parser.add_argument("slug", help="Game slug (e.g. klondike_draw_1)")
    parser.add_argument("--seed", type=int, default=None, help="Deal seed (default: from storyboard JSON, else 2)")
    parser.add_argument("--width", type=int, default=3840, help="Output width (default: 3840 for 4K)")
    parser.add_argument("--height", type=int, default=2160, help="Output height (default: 2160 for 4K)")
    parser.add_argument("--fps", type=int, default=60, help="Frame rate (default: 60)")
    parser.add_argument("--crf", type=int, default=14, help="x264 CRF quality (lower = higher quality, default: 14)")
    parser.add_argument(
        "--preset",
        type=str,
        default="Minimal Elegant",
        help="Transient visual preset name or ID for SolEngine (default: 'Minimal Elegant'; pass '' to use saved settings)",
    )
    parser.add_argument(
        "--encoder",
        choices=["auto", "nvenc", "amf", "qsv", "videotoolbox", "x264"],
        default="auto",
        help="Video encoder (default: auto-detect hardware GPU encoder, fallback to x264)",
    )
    parser.add_argument(
        "--thumb-sec",
        type=float,
        default=None,
        help="Timestamp in seconds to capture the 1280x720 YouTube thumbnail (default: auto post-intro ~8.5s)",
    )
    parser.add_argument(
        "--thumb-only",
        action="store_true",
        help="Skip video rendering/muxing and generate only the 1280x720 thumbnail (renders 1 clean offscreen frame via solengine.exe unless --thumb-input is given)",
    )
    parser.add_argument(
        "--thumb-input",
        type=str,
        default=None,
        help="Optional source MP4 or image path for --thumb-only (skips solengine.exe capture)",
    )
    parser.add_argument(
        "--game-name",
        type=str,
        default=None,
        help="Override display game name on the thumbnail plaque (default: auto-detected from storyboard/timeline)",
    )
    parser.add_argument(
        "--no-thumb-overlay",
        action="store_true",
        help="Save raw un-darkened 1280x720 frame without the bottom logo/title plaque",
    )
    parser.add_argument("--keep-raw", action="store_true", help="Keep frames.raw and audio.wav after encoding")
    args = parser.parse_args()

    game_out = os.path.join(OUT_ROOT, args.slug)
    os.makedirs(game_out, exist_ok=True)
    timeline_path = os.path.join(game_out, "timeline.dir")
    seo_slug = args.slug.replace("_", "-").lower()
    thumb_jpg = os.path.join(game_out, f"how-to-play-{seo_slug}-solitaire-thumbnail.jpg")
    thumb_sec = resolve_thumb_sec(timeline_path, args.thumb_sec)
    game_name = resolve_game_name(args.slug, timeline_path, args.game_name)
    resolved_seed = resolve_seed(args.slug, args.seed)
    exe_path = os.path.join(REPO_ROOT, "build", "Release", "solengine.exe")

    ffmpeg_bin = find_ffmpeg()

    if args.thumb_only:
        source_path = args.thumb_input
        tmp_capture_png = None
        try:
            if not source_path:
                if not os.path.exists(exe_path):
                    print(f"Error: {exe_path} not found. Build Release first or pass --thumb-input <mp4_or_image>.", file=sys.stderr)
                    return 1
                fd, tmp_capture_png = tempfile.mkstemp(prefix="sol_capture_", suffix=".png")
                os.close(fd)
                cmd_thumb = [
                    exe_path,
                    "--game", args.slug,
                    "--seed", str(resolved_seed),
                    "--width", "1280",
                    "--height", "720",
                    "--export-thumb", tmp_capture_png,
                ]
                if args.preset and args.preset.strip():
                    cmd_thumb.extend(["--preset", args.preset.strip()])
                print(f"[Thumb] Capturing clean 1280x720 frame for '{game_name}' (seed={resolved_seed}, preset='{args.preset}')...")
                cap = subprocess.run(cmd_thumb, cwd=REPO_ROOT)
                if cap.returncode != 0 or not os.path.exists(tmp_capture_png) or os.path.getsize(tmp_capture_png) == 0:
                    print("Error: SolEngine --export-thumb failed.", file=sys.stderr)
                    return cap.returncode or 1
                source_path = tmp_capture_png
            elif not os.path.exists(source_path):
                print(f"Error: --thumb-input file not found: {source_path}", file=sys.stderr)
                return 1

            ext = os.path.splitext(source_path)[1].lower()
            if ext not in (".png", ".jpg", ".jpeg", ".bmp", ".webp") and not ffmpeg_bin:
                print("Error: ffmpeg not found on PATH (required to extract a frame from MP4).", file=sys.stderr)
                return 1
            ok = generate_thumbnail(
                ffmpeg_bin or "",
                source_path,
                thumb_jpg,
                thumb_sec,
                game_name,
                add_overlay=not args.no_thumb_overlay,
            )
            if not ok:
                print("Error: Failed to generate thumbnail.", file=sys.stderr)
                return 1
            src_label = "solengine --export-thumb" if tmp_capture_png else os.path.basename(source_path)
            print(f"[Done] Thumbnail: {thumb_jpg} (source={src_label}, title='{game_name}')")
            return 0
        finally:
            if tmp_capture_png and os.path.exists(tmp_capture_png):
                os.remove(tmp_capture_png)

    if not ffmpeg_bin:
        print("Error: ffmpeg not found on PATH.", file=sys.stderr)
        print("Install it once via:  winget install Gyan.FFmpeg", file=sys.stderr)
        return 1

    if not os.path.exists(exe_path):
        print(f"Error: {exe_path} not found. Build Release first.", file=sys.stderr)
        return 1

    if not os.path.exists(timeline_path):
        print(f"Error: {timeline_path} not found. Run generate_walkthrough.py first.", file=sys.stderr)
        return 1

    raw_dir = os.path.join(game_out, "_raw")
    os.makedirs(raw_dir, exist_ok=True)

    resolved_encoder = detect_best_encoder(ffmpeg_bin) if args.encoder == "auto" else args.encoder
    print(f"[1/2] Streaming {args.width}x{args.height} @ {args.fps}fps directly into ffmpeg (encoder: {resolved_encoder})...")
    log_path = os.path.join(raw_dir, "export.log")
    if os.path.exists(log_path):
        os.remove(log_path)
    cmd_render = [
        exe_path,
        "--game", args.slug,
        "--seed", str(resolved_seed),
        "--director", timeline_path,
        "--export-video", raw_dir,
        "--ffmpeg-bin", ffmpeg_bin,
        "--video-encoder", resolved_encoder,
        "--width", str(args.width),
        "--height", str(args.height),
        "--fps", str(args.fps),
    ]
    if args.preset and args.preset.strip():
        cmd_render.extend(["--preset", args.preset.strip()])
    proc = subprocess.Popen(cmd_render, cwd=REPO_ROOT)
    last_pos = 0
    while proc.poll() is None:
        if os.path.exists(log_path):
            with open(log_path, "r", encoding="utf-8", errors="replace") as lf:
                lf.seek(last_pos)
                chunk = lf.read()
                if chunk:
                    print(chunk, end="", flush=True)
                    last_pos = lf.tell()
        import time
        time.sleep(0.5)
    if os.path.exists(log_path):
        with open(log_path, "r", encoding="utf-8", errors="replace") as lf:
            lf.seek(last_pos)
            chunk = lf.read()
            if chunk:
                print(chunk, end="", flush=True)
    if proc.returncode != 0:
        print("Error: SolEngine offline export failed.", file=sys.stderr)
        return proc.returncode

    video_only = os.path.join(raw_dir, "video_only.mp4")
    audio_wav = os.path.join(raw_dir, "audio.wav")
    seo_slug = args.slug.replace("_", "-").lower()
    res_tag = "4k" if args.height >= 2160 else ("1440p" if args.height >= 1440 else f"{args.height}p")
    out_mp4 = os.path.join(game_out, f"how-to-play-{seo_slug}-solitaire-{res_tag}{args.fps}fps.mp4")

    print(f"[2/2] Muxing audio + video -> {out_mp4} ...")
    cmd_ffmpeg = [
        ffmpeg_bin, "-y",
        "-i", video_only,
        "-i", audio_wav,
        "-c:v", "copy",
        "-c:a", "aac",
        "-b:a", "320k",
        "-movflags", "+faststart",
        out_mp4,
    ]
    enc = subprocess.run(cmd_ffmpeg, cwd=REPO_ROOT)
    if enc.returncode != 0:
        print("Error: ffmpeg muxing failed.", file=sys.stderr)
        return enc.returncode

    if not args.keep_raw:
        for p in (video_only, audio_wav):
            if os.path.exists(p):
                os.remove(p)

    thumb_ok = generate_thumbnail(
        ffmpeg_bin,
        out_mp4,
        thumb_jpg,
        thumb_sec,
        game_name,
        add_overlay=not args.no_thumb_overlay,
    )

    print(f"\n[Done] Exported: {out_mp4}")
    if thumb_ok and os.path.exists(thumb_jpg):
        print(f"       Thumbnail: {thumb_jpg} (t={thumb_sec:.2f}s, title='{game_name}')")
    return 0


if __name__ == "__main__":
    sys.exit(main())
