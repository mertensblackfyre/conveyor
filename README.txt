# conveyor
-------------------
a simple backup utility tailored for my use case


# Dependencies
-------------------
- logalter::logalter (my custom logging lib)
- fmt
- tomlplusplus
- libarchive
- openssl

# Options
-------------------
--backup    Create archive backups from configured targets
--upload    Upload archives to configured remote storage
--verify    Verify archive integrity using checksums
--prune     Remove old archives according to retention rules
--all       Run backup, verify, prune, and upload steps
--help      Display this usage message
