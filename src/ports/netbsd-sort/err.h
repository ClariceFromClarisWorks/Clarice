void err(int, const char *, ...) __attribute__((noreturn));
void errx(int, const char *, ...) __attribute__((noreturn));
void warn(const char *, ...);
void warnx(const char *, ...);

void errc(int, int, const char *, ...) __attribute__((noreturn));

void warnc(int, const char *, ...);
