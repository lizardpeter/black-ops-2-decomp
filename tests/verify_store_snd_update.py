"""Run the sound worker replay in the Store three-executable workflow."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent / "replay"))
import verify_snd_update

if __name__ == "__main__":
    for mode in ("mp", "zm", "sp"):
        verify_snd_update.main(pathlib.Path(sys.argv[1]) / ('t6'+mode+'.exe'), f"t6{mode}_msstore")
        print(f"Store {mode}: sound worker passed")
