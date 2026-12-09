# Access gate

While CG is in private testing, the app asks for a personal access code
before any window opens (`Cg::Access::Unlock()`).

- The source holds only a salted hash of the code (SHA-256 repeated 100 000
  times), so the public repository does not reveal it.
- A correct code is saved to `tdata/cg_access` and checked again on every
  start; cancelling the prompt quits the app.
- This stops people who download a release from using it. It cannot stop
  someone who builds CG from source and removes the check; they would also
  need their own Telegram `api_id`.
- To change the code, replace `kSalt` and `kExpectedHash` in
  `access_gate.cpp` (`hash = sha256^100000(salt + CODE)`, raw bytes between
  rounds, hex at the end; the code is compared upper-cased and trimmed).
