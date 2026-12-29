# fuzz_ortc_caps: ortc::getRecvRtpCapabilities reads an absent key of the extended capabilities

`crash-input` aborts the harness with nlohmann::json's `JSON_ASSERT(m_value.object->find(key) != end())`
(json.hpp:21313, `operator[](const key&) const` on a missing key). Without assertions (release builds, NDEBUG)
the same access is undefined behaviour. Reproduce: `/mayhem/fuzz_ortc_caps-standalone crash-input`.
Fix: use `find()`/`contains()` (or `at()`) for keys that may be absent. Kept out of `testsuite/` so it is not replayed as a seed.
