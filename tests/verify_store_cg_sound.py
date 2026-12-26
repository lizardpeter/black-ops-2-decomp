"""Run the client sound replay on all three executable layouts, including Campaign."""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent / "replay"))
import verify_cg_sound
import verify_cg_sound_spatial
import verify_cg_sound_loops
import verify_cg_sound_whizby
import verify_cg_sound_listener

if __name__ == "__main__":
    for mode in ("mp", "zm", "sp"):
        exe = pathlib.Path(sys.argv[1]) / ('t6'+mode+'.exe')
        verify_cg_sound.main(exe, f"t6{mode}_msstore")
        verify_cg_sound_spatial.main(exe, f"t6{mode}_msstore")
        verify_cg_sound_loops.main(exe, f"t6{mode}_msstore")
        verify_cg_sound_whizby.main(exe, f"t6{mode}_msstore")
        verify_cg_sound_listener.main(exe, f"t6{mode}_msstore")
        print(f"Store {mode}: client sound playback and spatial audio passed")
