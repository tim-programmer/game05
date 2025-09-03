# import numpy as np
# import simpleaudio as sa

# frequency = 440  # Our played note will be 440 Hz
# fs = 44100  # 44100 samples per second
# seconds = 3  # Note duration of 3 seconds

# # Generate array with seconds*sample_rate steps, ranging between 0 and seconds
# t = np.linspace(0, seconds, seconds * fs, False)

# # Generate a 440 Hz sine wave
# note = np.sin(frequency * t * 2 * np.pi)

# # Ensure that highest value is in 16-bit range
# audio = note * (2**15 - 1) / np.max(np.abs(note))
# # Convert to 16-bit data
# audio = audio.astype(np.int16)

# # Start playback
# play_obj = sa.play_buffer(audio, 1, 2, fs)

# # Wait for playback to finish before exiting
# play_obj.wait_done()

#!/usr/bin/env python3
"""Play a sine signal."""
import argparse
import sys

import numpy as np
from scipy import signal
import sounddevice as sd


def int_or_str(text):
    """Helper function for argument parsing."""
    try:
        return int(text)
    except ValueError:
        return text


parser = argparse.ArgumentParser(add_help=False)
parser.add_argument(
    '-l', '--list-devices', action='store_true',
    help='show list of audio devices and exit')
args, remaining = parser.parse_known_args()
if args.list_devices:
    print(sd.query_devices())
    parser.exit(0)
parser = argparse.ArgumentParser(
    description=__doc__,
    formatter_class=argparse.RawDescriptionHelpFormatter,
    parents=[parser])
parser.add_argument(
    'frequency', nargs='?', metavar='FREQUENCY', type=float, default=500,
    help='frequency in Hz (default: %(default)s)')
parser.add_argument(
    '-d', '--device', type=int_or_str,
    help='output device (numeric ID or substring)')
parser.add_argument(
    '-a', '--amplitude', type=float, default=0.2,
    help='amplitude (default: %(default)s)')
args = parser.parse_args(remaining)

start_idx = 0

try:
    samplerate = sd.query_devices(args.device, 'output')['default_samplerate']

    def callback(outdata, frames, time, status):
        if status:
            print(status, file=sys.stderr)
        global start_idx
        t = (start_idx + np.arange(frames)) / samplerate
        t = t.reshape(-1, 1)
        #outdata[:] = args.amplitude * np.sin(2 * np.pi * args.frequency * t)
        outdata[:] = args.amplitude * signal.sawtooth(2 * np.pi * args.frequency * t, 0.9)
        start_idx += frames

    with sd.OutputStream(device=args.device, channels=1, callback=callback,
                         samplerate=samplerate):
        print('#' * 80)
        print('press Return to quit')
        print('#' * 80)
        input()
except KeyboardInterrupt:
    parser.exit('')
except Exception as e:
    parser.exit(type(e).__name__ + ': ' + str(e))