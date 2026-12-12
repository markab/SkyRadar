// Logic checks that need no window: geo maths, the feed parser against
// recorded replies, the aircraft store and the alert engine. Run by
// `skyradar-sim --selftest`, and by CI on every push.

#pragma once

int selftest_run();  // 0 when every check passes
