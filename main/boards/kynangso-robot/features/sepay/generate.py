"""Build the local SePay phrase bank with Piper and ffmpeg."""
import io
import struct
import subprocess
import sys
import wave
import zlib
from pathlib import Path

from piper_tts import PiperVoice, SynthesisConfig

# Order matches Token in credit_voice.cc.
WORDS = "không một hai ba bốn năm sáu bảy tám chín mười mươi mốt lăm trăm lẻ nghìn triệu tỷ đồng".split()
WORDS += ["Bạn vừa nhận được", "Bạn vừa nhận được chuyển khoản.", "Đây là thông báo thử."]


def packets(ogg):
    pos = 0
    packet = bytearray()
    while pos < len(ogg):
        assert ogg[pos:pos+4] == b"OggS"
        count = ogg[pos+26]
        sizes = ogg[pos+27:pos+27+count]
        pos += 27 + count
        for size in sizes:
            packet.extend(ogg[pos:pos+size])
            pos += size
            if size < 255:
                if not packet.startswith((b"OpusHead", b"OpusTags")):
                    yield struct.pack("<H", len(packet)) + packet
                packet.clear()


def render(text):
    wav = io.BytesIO()
    with wave.open(wav, "wb") as out:
        voice.synthesize_wav(text, out, SynthesisConfig(length_scale=1.18))
    result = subprocess.run([
        "ffmpeg", "-loglevel", "error", "-i", "pipe:0", "-af",
        "silenceremove=start_periods=1:start_threshold=-55dB:start_silence=0.04,"
        "areverse,silenceremove=start_periods=1:start_threshold=-55dB:start_silence=0.05,areverse,"
        "atempo=0.83,volume=-3dB,apad=pad_dur=0.11",
        "-ar", "16000", "-ac", "1", "-c:a", "libopus", "-b:a", "32k",
        "-frame_duration", "60", "-f", "ogg", "pipe:1"
    ], input=wav.getvalue(), capture_output=True, check=True)
    data = b"".join(packets(result.stdout))
    assert data, text
    return data


if __name__ == "__main__":
    voice = PiperVoice.load(sys.argv[1])
    clips = [render(text) for text in WORDS]
    offsets = [4 * (len(clips) + 1)]
    for clip in clips:
        offsets.append(offsets[-1] + len(clip))
    data = struct.pack(f"<{len(offsets)}I", *offsets) + b"".join(clips)
    assert len(data) + 4 < 65536
    Path(__file__).with_name("sepay_vi.pack").write_bytes(data + struct.pack("<I", zlib.crc32(data)))
    print("Clip sizes:", list(map(len, clips)))
