"""Run the playback replay against all three Store builds."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent / "replay"))
import verify_snd_playback
import verify_snd_play_internal

if __name__ == "__main__":
    for mode in ("mp", "zm", "sp"):
        exe = pathlib.Path(sys.argv[1]) / ('t6'+mode+'.exe')
        verify_snd_playback.main(exe, f"t6{mode}_msstore")
        verify_snd_play_internal.main(exe, f"t6{mode}_msstore")
        print(f"Store {mode}: playback handles and commands passed")
