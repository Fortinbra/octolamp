# Orchestration: Bartholomew Roberts

**Agent:** Bartholomew Roberts (Platform Dev)  
**Mode:** background  
**Authorized Inputs:** `.gitignore`, `firmware/`, `firmware/build`, `README.md`  
**Requested By:** Fortinbra  

## Outcome

Updated `.gitignore` to ignore local .copilot state, per-user VS Code JSON files, and Pico/CMake/Ninja firmware build outputs under firmware/, while keeping firmware source, docs, and checked-in config visible to Git. Verified current local artifacts are ignored as intended.

## Artifacts

- `.gitignore` (updated)
- `.squad/decisions/inbox/bartholomew-roberts-firmware-gitignore-hygiene.md` (decision)
- `.squad/agents/bartholomew-roberts/history.md` (updated)
