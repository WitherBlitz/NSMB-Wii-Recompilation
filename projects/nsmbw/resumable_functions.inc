// Save states: translated functions emitted resumable at their call sites (the translator's
// ResumableFunctionRewriter, emit-build-shards --resumable-functions). Every function on a guest thread's
// call chain when a state is saved must be listed, or saving is refused ("function 0x... not resumable").
// Found with NSMBW_STATE_PROBE=<retraces> (runtime/src/standalone_save_state.cpp), which logs
// "[state] probe needs resumable 0x...". The runtime includes this file too (save_state.cpp).

// The boot thread: main starts dMain's thread and suspends itself.
0x80004050,  // __start
0x800C9F90,  // main

// The game's main thread (dMain): every frame waits for the retrace in EGG's AsyncDisplay.
0x800C9F60,  // dMain::main01
0x800C9F40,  // dMain::Execute
0x800E4E40,  // dSys_c::execute
0x800E46E0,  // dSys_c::beginFrame
0x802BB660,  // EGG::AsyncDisplay::beginFrame

// The disc thread (mDvd): waits for work in mDvd_param_c::waitForKick, a stub into OSSleepThread.
0x8016B190,  // mDvd::main
0x8016B770,  // mDvd_param_c::mainLoop

// The save thread (dNandThread_c).
0x800CF9D0,  // dNandThread_c::run
0x801B3150,  // OSWaitCond

// Sound: nw4r::snd's sound and task threads, and the HOME Menu's sound thread.
0x8027B960,  // nw4r::snd::detail::SoundThread::SoundThreadFunc
0x80280600,  // nw4r::snd::detail::TaskThread::ThreadFunc
0x802803D0,  // nw4r::snd::detail::TaskManager::WaitTask
0x80174560,  // HBMAxSound AudioSoundThreadProc

// nw4r::db's debug thread.
0x80234860,  // nw4r::db::RunThread_
