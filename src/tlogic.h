/* Keypad Timer - pure timer logic (no Win32), unit-testable. MIT (c) zmlworks */
#ifndef TLOGIC_H
#define TLOGIC_H

#define TL_MAX_SEC (99 * 3600 + 59 * 60 + 59) /* 99:59:59 */
#define TL_FADE_START 0.2 /* alarm starts at 20 % of full (amplitude) */

typedef enum { TL_IDLE, TL_RUN, TL_PAUSE, TL_ALARM } TLState;

typedef struct {
    TLState st;
    int disp;            /* IDLE: duration in seconds (normalized); display may differ until start */
    int raw_h, raw_m, raw_s; /* IDLE display fields; minutes/seconds may be 60-99 until start */
    int sw;              /* 1 = stopwatch (counts up), started with 0:00:00 shown */
    long long end_ms;    /* RUN: timer end time, or stopwatch start time (ms) */
    long long rem_ms;    /* PAUSE: timer ms left, or stopwatch ms elapsed */
    long long alarm_ms;  /* ALARM: time the alarm started */
    int remembered;      /* the time of the last START from IDLE */
    int entry;           /* digits typed, as integer HMM (max 4 digits) */
    int ndig;            /* digits typed so far; 0 = next digit starts fresh */
    int muted;           /* ALARM: 1 if the user silenced the ring; count-up continues */
    int repeat;          /* 1 = repeat mode (session only): no alarm, restart the same duration at 0 */
} Timer;

void tl_init(Timer *t, int remembered);
int  tl_entry_to_sec(int entry);         /* "130" -> 1h30m, "90" -> 1h30m (normalized duration) */
int  tl_display(const Timer *t, long long now); /* seconds to show (IDLE: normalized duration) */
/* 6 display digits HHMMSS. dig[0] is -1 when tens-of-hours is hidden (zero).
   In IDLE, minutes may be 0-99 (shown as typed / added, carried at 60 only at start).
   Seconds carry into minutes at 60 immediately during entry. */
void tl_digits(const Timer *t, long long now, int dig[6]);
/* Button actions. Each returns 1 if something changed, 0 if ignored. */
int  tl_digit(Timer *t, int d, long long now);
int  tl_add(Timer *t, int sec, long long now);
int  tl_startstop(Timer *t, long long now);
int  tl_reset(Timer *t, long long now);
int  tl_backspace(Timer *t, long long now); /* idle: seconds first (see tl_backspace), else last H/M digit */
int  tl_stop_alarm(Timer *t);
int  tl_silence(Timer *t, long long now); /* stop the ring only if sounding; keep counting */
/* Returns 1 when a running timer has just reached 0 (enters ALARM), or 2 in repeat mode
   (restarts the same duration from the moment it reached 0, no alarm). */
int  tl_tick(Timer *t, long long now);
void tl_repeat(Timer *t, int on); /* repeat on/off; turning it on stops a ringing alarm */
/* RUN: 1 while the colon is lit (first half of each second); otherwise always 1.
   ALARM: lit while ringing; after the ring, blinks like a stopwatch. */
int  tl_colon_on(const Timer *t, long long now);
/* ms until the shown second or the colon changes (RUN or ALARM), else -1 */
long long tl_next_change_ms(const Timer *t, long long now);
/* 1 while ALARM, not silenced, and the synthesized ring is still playing (first TL_RING_SEC). */
int  tl_ringing(const Timer *t, long long now);
/* During ringing: 1 in the first half of each elapsed second (so the count is visible). Otherwise 1. */
int  tl_alarm_lit(const Timer *t, long long now);
/* First significant digit in HH:MM:SS (0 = tens of hours .. 5 = ones of seconds; 6 = none). */
int  tl_sig_from(int sec);
/* 1 if display digit i (0..5) of `sec` is a visible non-zero. */
int  tl_digit_nz(int sec, int i);
/* 1 if IDLE setting digit i (0..5) should be red: each non-zero digit;
   the ones of minutes when the tens of minutes is set (0:30, 1:30);
   the ones of seconds when seconds are non-zero (0:00:30 lights 3 and 0).
   Hours only (1:00:00) leaves the minutes zeros in the usual ink. */
int  tl_setting_red(const Timer *t, int i);
/* Accent: 0 = all normal, 1 = setting (red digits), 2 = stopwatch / overtime (blue suffix). */
int  tl_accent(const Timer *t, long long now);
/* Alarm gain 0..1 at t seconds after the alarm started (fade-in from TL_FADE_START). */
double tl_alarm_gain(double t, double fade_sec);

/* ---- generated sounds (no sound files) ---- */
#define TL_SR        22050
#define TL_TONE_HZ   2000.0
#define TL_AMP       (0.36 * 0.3)  /* 30 % of v0.1's default level */
#define TL_FADE_SEC  30            /* fades in over 30 s ... */
#define TL_RING_SEC  120           /* ... and stops 2 min after it starts ringing */
/* alarm sample n: 4 short beeps per second, fading in, silent after TL_RING_SEC */
short tl_alarm_sample(long long n);
/* button click sample n of a clip of len samples, same peak as the alarm at full */
short tl_click_sample(long n, long len);
#define TL_REPEAT_SEC 2            /* repeat: 2 bursts of 4 beeps ("ピピピピ" twice), 2 s */
#define TL_REPEAT_VOL 0.8          /* repeat: 80 % of the alarm's full level, no fade */
short tl_repeat_sample(long long n);

#endif
