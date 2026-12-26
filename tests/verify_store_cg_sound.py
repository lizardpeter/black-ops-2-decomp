"""Run the client sound replay on all three executable layouts, including Campaign."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent / "replay"))
import verify_cg_sound

if __name__ == "__main__":
    for mode in ("mp", "zm", "sp"):
        verify_cg_sound.main(pathlib.Path(sys.argv[1]) / ('t6'+mode+'.exe'), f"t6{mode}_msstore")
        print(f"Store {mode}: client sound playback passed")
