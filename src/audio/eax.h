#pragma once
// Phase 4: restore DirectSound3D hardware buffers + EAX for Miles' EAX
// providers by routing dsound.dll to DSOAL (DirectSound on OpenAL Soft).
namespace qol::eax {
void install();  // must run at DLL load: Miles loads DSOUND.DLL during startup
}
