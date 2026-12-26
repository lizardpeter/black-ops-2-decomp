"""Replay sound bank helpers on each of the three hash-pinned Store executables."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent / "replay"))
import verify_snd_bank
import verify_snd_bank_io

if __name__ == "__main__":
    for mode in ("mp", "zm", "sp"):
        verify_snd_bank.main(pathlib.Path(sys.argv[1]) / ('t6'+mode+'.exe'), f"t6{mode}_msstore")
        verify_snd_bank_io.main(pathlib.Path(sys.argv[1]) / ('t6'+mode+'.exe'), f"t6{mode}_msstore")
        print(f"Store {mode}: sound bank replay passed")
