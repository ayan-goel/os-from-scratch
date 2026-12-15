# sbase cksum

The MIT-licensed `cksum.c`, `arg.h` and `LICENSE` come unchanged from
[sbase 0.1](https://dl.suckless.org/sbase/sbase-0.1.tar.gz), archive SHA-256
`86f6bb67bcc7df3ba7a3f11da72eaeb2cf58c23e9a35a7dbcd316395d934c634`.

The local `util.h` supplies the diagnostic and shutdown helpers. Summit's
libc supplies startup, argv, file descriptors, formatted output and string
functions. Run `cksum notes.txt` on a saved file. The guest test compares
the printed CRC and byte count to the build host's POSIX cksum.
