#pragma once
// Scripted test runs for remote verification on the test devices.
// Start the game with "+set qol_autotest <name>" to run
// <game>/cod2qol/autotest/<name>.cfg: one console command per line,
// "wait <ms>" pauses, '#' starts a comment. Every line is logged.
namespace qol::autotest {
void install();
bool requested();  // an autotest was requested for this run (cod2qol/autotest.next)
}
