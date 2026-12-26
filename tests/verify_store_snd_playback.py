"""Run the playback replay against all three Store builds."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent / "replay"))
import verify_snd_playback

if __name__ == "__main__":
    for mode in ("mp", "zm", "sp"):
        verify_snd_playback.main(pathlib.Path(sys.argv[1]) / ('t6'+mode+'.exe'), f"t6{mode}_msstore")
        print(f"Store {mode}: playback handles passed")
