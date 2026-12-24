// When to try again after the Claude usage limit. Pure, so it can be tested.

const MINUTE = 60_000;
const RETRY = 30 * MINUTE;
const MARGIN = 2 * MINUTE; // The limit may renew slightly after the stated time.
const LONGEST_WAIT = 6 * 60 * MINUTE;

/**
 * Returns when to try again, or null when the error is not a usage limit.
 *
 * The message looks like "You've hit your 5-hour limit · resets 3:20am
 * (America/Sao_Paulo)", in this PC's time zone. Without a time, or with one so
 * far ahead that it has probably just passed, it tries again in 30 minutes.
 */
export function retryAt(message: string, now: Date): Date | null {
  if (!/hit your [^\n]{0,40}limit|usage limit reached/i.test(message)) return null;
  const retry = new Date(now.getTime() + RETRY);

  const time = /resets (\d{1,2})(?::(\d{2}))?\s*(am|pm)\b/i.exec(message);
  if (!time) return retry;

  const reset = new Date(now);
  reset.setHours((Number(time[1]) % 12) + (time[3].toLowerCase() === "pm" ? 12 : 0), Number(time[2] ?? 0), 0, 0);
  if (reset <= now) reset.setDate(reset.getDate() + 1);
  if (reset.getTime() - now.getTime() > LONGEST_WAIT) return retry;
  return new Date(reset.getTime() + MARGIN);
}
