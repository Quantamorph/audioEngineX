// M3.2 tests - ADSR envelope. Returns non-zero on failure.
#include <ae/dsp/DSP.h>

#include <cstdio>

using namespace ae;

namespace {

int g_failures = 0;

void Check(bool cond, const char* what) {
	if (!cond) {
		std::printf("FAIL: %s\n", what);
		++g_failures;
	}
}

void TestAttackDecaySustain() {
	dsp::Adsr env;
	env.Prepare(48000.0f); // 1 s = 48000 samples
	env.SetAttack(0.1f);    // 4800 samples to peak
	env.SetDecay(0.1f);     // 4800 samples to sustain
	env.SetSustain(0.5f);
	env.SetRelease(0.1f);

	env.GateOn();
	Check(env.CurrentStage() == dsp::Adsr::Stage::Attack, "starts in attack");

	// Run attack to completion.
	for (int i = 0; i < 4800; ++i) env.Process();
	Check(env.Value() > 0.99f, "reached peak after attack");
	Check(env.CurrentStage() == dsp::Adsr::Stage::Decay, "enters decay");

	// Run decay to completion.
	for (int i = 0; i < 4800; ++i) env.Process();
	Check(env.Value() > 0.49f && env.Value() < 0.51f, "settles at sustain");
	Check(env.CurrentStage() == dsp::Adsr::Stage::Sustain, "enters sustain");

	// Sustain holds.
	const f32 held = env.Value();
	for (int i = 0; i < 1000; ++i) env.Process();
	Check(env.Value() == held, "sustain holds level");
}

void TestRelease() {
	dsp::Adsr env;
	env.Prepare(48000.0f);
	env.SetAttack(0.0f); // instant
	env.SetDecay(0.0f);
	env.SetSustain(1.0f);
	env.SetRelease(0.1f); // 4800 samples

	env.GateOn();
	env.Process(); // -> decay/sustain at 1.0
	Check(env.Value() > 0.99f, "at sustain 1.0");

	env.GateOff();
	Check(env.CurrentStage() == dsp::Adsr::Stage::Release, "enters release");

	for (int i = 0; i < 4800; ++i) env.Process();
	Check(env.Value() < 0.001f, "release reaches zero");
	Check(env.IsIdle(), "idle after release");
}

void TestRetrigger() {
	dsp::Adsr env;
	env.Prepare(48000.0f);
	env.SetAttack(0.05f);
	env.SetSustain(0.8f);
	env.GateOn();
	for (int i = 0; i < 1000; ++i) env.Process();
	Check(env.Value() > 0.0f, "mid-attack has value");

	// Retrigger restarts from zero.
	env.GateOn();
	Check(env.Value() == 0.0f, "retrigger resets to zero");
	Check(env.CurrentStage() == dsp::Adsr::Stage::Attack, "retrigger -> attack");
}

} // namespace

int main() {
	TestAttackDecaySustain();
	TestRelease();
	TestRetrigger();

	if (g_failures != 0) {
		std::printf("%d test(s) failed\n", g_failures);
		return 1;
	}
	std::printf("M3.2 adsr tests passed\n");
	return 0;
}