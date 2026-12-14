#pragma once
// Phase 3: precise frame limiter replacing the engine's integer-millisecond
// Sleep(0) busy loop in Com_Frame.
namespace qol::fps {
void install();
}
