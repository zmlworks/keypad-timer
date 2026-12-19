/* Keypad Timer - pure timer logic. MIT (c) zmlworks */
#include "tlogic.h"
#include <math.h>

static int clampsec(long long s) { return s < 0 ? 0 : s > TL_MAX_SEC ? TL_MAX_SEC : (int)s; }

/* Split a normalized duration into 0-99 / 0-59 / 0-59 display fields. */
static void set_raw_norm(Timer *t, int sec)
{
    int s = clampsec(sec);
    t->raw_h = s / 3600;
    t->raw_m = s / 60 % 60;
    t->raw_s = s % 60;
    t->disp = s;
}

/* IDLE duration from the (possibly un-normalized) raw fields. Minutes may be 60-99 until start. */
static void sync_disp(Timer *t)
{
    t->disp = clampsec((long long)t->raw_h * 3600 + (long long)t->raw_m * 60 + t->raw_s);
}

void tl_init(Timer *t, int remembered)
{
    t->st = TL_IDLE;
    t->remembered = clampsec(remembered);
    set_raw_norm(t, t->remembered);
    t->sw = 0;
    t->end_ms = t->rem_ms = t->alarm_ms = 0;
    t->entry = 0;
    t->ndig = 0;
    t->muted = 0;
    t->repeat = 0;
}

int tl_entry_to_sec(int entry)
{
    int h = entry / 100, m = entry % 100;
    return clampsec((long long)h * 3600 + (long long)m * 60);
}

/* Counter in ms: timer = ms left, stopwatch / overtime = ms elapsed (capped) */
static long long value_ms(const Timer *t, long long now)
{
    long long v;
    if (t->st == TL_ALARM) v = now - t->alarm_ms;
    else if (t->st == TL_PAUSE) v = t->rem_ms;
    else if (t->sw) v = now - t->end_ms;
    else v = t->end_ms - now;
    return v < 0 ? 0 : v > TL_MAX_SEC * 1000LL ? TL_MAX_SEC * 1000LL : v;
}

int tl_display(const Timer *t, long long now)
{
    long long v = value_ms(t, now);
    switch (t->st) {
    case TL_RUN:
    case TL_PAUSE: return (int)(t->sw ? v / 1000 : (v + 999) / 1000);
    case TL_ALARM: return (int)(v / 1000);   /* elapsed since the timer reached 0 */
    default:       return t->disp;
    }
}

void tl_digits(const Timer *t, long long now, int dig[6])
{
    int h, m, s;
    if (t->st == TL_IDLE) {
        h = t->raw_h;
        m = t->raw_m;
        s = t->raw_s;
    } else {
        int sec = tl_display(t, now);
        h = sec / 3600;
        m = sec / 60 % 60;
        s = sec % 60;
    }
    dig[0] = h / 10 ? h / 10 : -1;
    dig[1] = h % 10;
    dig[2] = m / 10;
    dig[3] = m % 10;
    dig[4] = s / 10;
    dig[5] = s % 10;
}

int tl_ringing(const Timer *t, long long now)
{
    return t->st == TL_ALARM && !t->muted && now - t->alarm_ms < TL_RING_SEC * 1000LL;
}

int tl_alarm_lit(const Timer *t, long long now)
{
    if (!tl_ringing(t, now)) return 1;
    return (now - t->alarm_ms) % 1000 < 500;   /* lit on the first half of each second */
}

int tl_sig_from(int sec)
{
    int s = clampsec(sec), d[6], i;
    if (s <= 0) return 6;
    d[0] = s / 36000; d[1] = s / 3600 % 10;
    d[2] = s / 600 % 6; d[3] = s / 60 % 10;
    d[4] = s % 60 / 10; d[5] = s % 10;
    for (i = 0; i < 6; i++) if (d[i] > 0) return i;
    return 6;
}

int tl_digit_nz(int sec, int i)
{
    int s = clampsec(sec), d;
    if (i < 0 || i > 5) return 0;
    d = i == 0 ? s / 36000 : i == 1 ? s / 3600 % 10
      : i == 2 ? s / 600 % 6 : i == 3 ? s / 60 % 10
      : i == 4 ? s % 60 / 10 : s % 10;
    return d > 0;   /* hidden tens-of-hours (0) is not non-zero */
}

int tl_setting_red(const Timer *t, int i)
{
    int dig[6];
    if (t->st != TL_IDLE || t->disp <= 0 || i < 0 || i > 5) return 0;
    tl_digits(t, 0, dig);
    if (dig[i] > 0) return 1;
    if (i == 3 && t->raw_m / 10 > 0) return 1;   /* ones of minutes, when the tens is set (0:30, 1:30) */
    return i == 5 && t->raw_s > 0;               /* ones of seconds, when seconds are present */
}

int tl_accent(const Timer *t, long long now)
{
    if (tl_display(t, now) <= 0) return 0;
    if (t->st == TL_ALARM || t->sw) return 2;   /* blue: stopwatch or overtime */
    if (t->st != TL_IDLE) return 0;             /* countdown / pause: all normal ink */
    return 1;                                   /* setting: red on each non-zero digit */
}

int tl_stop_alarm(Timer *t)
{
    if (t->st != TL_ALARM) return 0;
    t->st = TL_IDLE;
    set_raw_norm(t, t->remembered);   /* restore the normalized duration that was timed */
    t->ndig = 0;
    t->muted = 0;
    return 1;
}

int tl_silence(Timer *t, long long now)
{
    if (!tl_ringing(t, now)) return 0;
    t->muted = 1;   /* sound and blink stop; overtime count continues */
    return 1;
}

int tl_digit(Timer *t, int d, long long now)
{
    (void)now;
    if (t->st == TL_ALARM) return tl_stop_alarm(t);
    if (t->st != TL_IDLE || d < 0 || d > 9) return 0;
    if (t->ndig == 0) t->entry = 0;          /* fresh input, no appending */
    t->entry = (t->entry * 10 + d) % 10000;  /* keep the last 4 digits */
    if (t->ndig < 4) t->ndig++;
    t->raw_h = t->entry / 100;
    t->raw_m = t->entry % 100;
    /* keep raw_s: digit keys replace H:M only (0:05:20 then 1 -> 0:01:20) */
    sync_disp(t);
    return 1;
}

int tl_add(Timer *t, int sec, long long now)
{
    long long rem;
    if (t->sw && t->st != TL_IDLE) return 0;   /* nothing to add to a stopwatch */
    switch (t->st) {
    case TL_ALARM: return tl_stop_alarm(t);
    case TL_IDLE: {
        /* 1分 adds to minutes (carry at 100 until start). 10秒/30秒 add to seconds and carry into minutes at 60 now. */
        long long rs = (long long)t->raw_s + (sec % 60);
        long long rm = (long long)t->raw_m + (sec / 60) + rs / 60;
        rs %= 60;
        long long rh = (long long)t->raw_h + rm / 100;
        rm %= 100;
        if (rh > 99) { rh = 99; rm = 99; rs = 59; }
        t->raw_h = (int)rh;
        t->raw_m = (int)rm;
        t->raw_s = (int)rs;
        sync_disp(t);
        t->ndig = 0;  /* next digit starts fresh */
        return 1;
    }
    case TL_PAUSE:
        rem = t->rem_ms + (long long)sec * 1000;
        t->rem_ms = rem > TL_MAX_SEC * 1000LL ? TL_MAX_SEC * 1000LL : rem;
        return 1;
    case TL_RUN:
        rem = t->end_ms - now + (long long)sec * 1000;
        if (rem > TL_MAX_SEC * 1000LL) rem = TL_MAX_SEC * 1000LL;
        t->end_ms = now + rem;
        return 1;
    }
    return 0;
}

int tl_startstop(Timer *t, long long now)
{
    switch (t->st) {
    case TL_IDLE:   /* a time shown starts the timer; 0:00:00 starts the stopwatch */
        sync_disp(t);                     /* 0:90:00 -> 1:30:00 only now */
        set_raw_norm(t, t->disp);
        t->sw = t->disp <= 0;
        t->remembered = t->disp;
        t->end_ms = t->sw ? now : now + (long long)t->disp * 1000;
        t->ndig = 0;
        t->st = TL_RUN;
        return 1;
    case TL_RUN:
        t->rem_ms = value_ms(t, now);
        t->st = TL_PAUSE;
        return 1;
    case TL_PAUSE:
        t->end_ms = t->sw ? now - t->rem_ms : now + t->rem_ms;
        t->st = TL_RUN;
        return 1;
    case TL_ALARM:
        return tl_stop_alarm(t);
    }
    return 0;
}

int tl_reset(Timer *t, long long now)
{
    (void)now;
    if (t->st != TL_IDLE) {          /* running, paused or ringing */
        t->st = TL_IDLE;
        set_raw_norm(t, t->remembered);
    } else if (t->raw_h != t->remembered / 3600 ||
               t->raw_m != t->remembered / 60 % 60 ||
               t->raw_s != t->remembered % 60) {
        set_raw_norm(t, t->remembered); /* back to the last measured time (normalized) */
    } else {
        set_raw_norm(t, 0);          /* second press: clear to 0 */
    }
    t->sw = 0;
    t->ndig = 0;
    t->muted = 0;
    return 1;
}

int tl_backspace(Timer *t, long long now)
{
    (void)now;
    if (t->st == TL_ALARM) return tl_stop_alarm(t);
    if (t->st != TL_IDLE) return 0;
    if (t->raw_s > 0) {               /* seconds first: >30 subtract 30, otherwise clear to 0 */
        t->raw_s = t->raw_s > 30 ? t->raw_s - 30 : 0;
        sync_disp(t);
        t->ndig = 0;                  /* next digit starts fresh */
        return 1;
    }
    if (t->ndig == 0) {               /* shown time (recalled/added): edit it as H MM digits */
        int e = t->raw_h * 100 + t->raw_m, n = 0, k;
        if (e == 0) return 0;
        for (k = e; k > 0; k /= 10) n++;
        t->entry = e;
        t->ndig = n;
    }
    t->entry /= 10;
    t->ndig--;
    if (t->entry == 0) t->ndig = 0;   /* nothing left: next digit starts fresh */
    t->raw_h = t->entry / 100;
    t->raw_m = t->entry % 100;
    t->raw_s = 0;
    sync_disp(t);
    return 1;
}

int tl_tick(Timer *t, long long now)
{
    if (t->st == TL_RUN && !t->sw && now >= t->end_ms) {
        if (t->repeat && t->remembered > 0) {   /* restart from the exact end, so no drift builds up */
            long long dur = (long long)t->remembered * 1000;
            t->end_ms += dur * ((now - t->end_ms) / dur + 1);
            return 2;
        }
        t->st = TL_ALARM;
        t->alarm_ms = now;
        t->muted = 0;
        return 1;
    }
    return 0;
}

void tl_repeat(Timer *t, int on)
{
    t->repeat = on;
    if (on && t->st == TL_ALARM) tl_stop_alarm(t);   /* repeat mode has no alarm */
}

int tl_colon_on(const Timer *t, long long now)
{
    long long v = value_ms(t, now);
    if (t->st == TL_ALARM) {
        if (tl_ringing(t, now)) return 1;          /* solid while the whole display blinks */
        return v % 1000 < 500;                     /* then blink like a stopwatch */
    }
    if (t->st != TL_RUN || (t->sw && v >= TL_MAX_SEC * 1000LL)) return 1;
    return t->sw ? v % 1000 < 500 : (v + 999) % 1000 >= 500;
}

long long tl_next_change_ms(const Timer *t, long long now)
{
    long long v = value_ms(t, now);
    if (t->st == TL_ALARM) {
        if (v >= TL_MAX_SEC * 1000LL) return -1;
        return 500 - v % 500;
    }
    if (t->st != TL_RUN || (t->sw && v >= TL_MAX_SEC * 1000LL)) return -1;
    if (t->sw) return 500 - v % 500;
    return v <= 0 ? 0 : (v - 1) % 500 + 1;
}

double tl_alarm_gain(double t, double fade_sec)
{
    if (fade_sec <= 0 || t >= fade_sec) return 1.0;
    if (t < 0) t = 0;
    return pow(TL_FADE_START, 1.0 - t / fade_sec);   /* straight line in dB, TL_FADE_START .. 1 */
}

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
static double tone(long long n)
{
    double t = (double)n / TL_SR;
    return 0.86 * sin(2 * M_PI * TL_TONE_HZ * t) + 0.14 * sin(4 * M_PI * TL_TONE_HZ * t);
}

/* 4 beeps of 70 ms (with 4 ms soft edges) in each second */
static double beeps(double t)
{
    double ph = fmod(t, 1.0);
    int k;
    for (k = 0; k < 4; k++) {
        double s = k * 0.12, e = s + 0.07;
        if (ph >= s && ph < e) return fmin(1.0, fmin(ph - s, e - ph) / 0.004);
    }
    return 0;
}

short tl_alarm_sample(long long n)
{
    double t = (double)n / TL_SR;
    if (t >= TL_RING_SEC) return 0;
    return (short)lrint(tone(n) * beeps(t) * tl_alarm_gain(t, TL_FADE_SEC) * TL_AMP * 32767);
}

short tl_repeat_sample(long long n)
{
    double t = (double)n / TL_SR;
    if (t >= TL_REPEAT_SEC) return 0;
    return (short)lrint(tone(n) * beeps(t) * TL_REPEAT_VOL * TL_AMP * 32767);
}

short tl_click_sample(long n, long len)
{
    double env = fmin(1.0, fmin(n / (TL_SR * 0.003), (double)(len - n) / (TL_SR * 0.006)));
    return (short)lrint(tone(n) * env * TL_AMP * 32767);
}
