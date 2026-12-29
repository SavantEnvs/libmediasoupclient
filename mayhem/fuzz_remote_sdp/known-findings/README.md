# fuzz_remote_sdp: RemoteSdp::Receive -> OfferMediaSection ctor reads an absent key of the offer RtpParameters

`crash-input` aborts the harness with nlohmann::json's `JSON_ASSERT(m_value.object->find(key) != end())`
(json.hpp:21313, `operator[](const key&) const` on a missing key). Without assertions (release builds, NDEBUG)
the same access is undefined behaviour. Reproduce: `/mayhem/fuzz_remote_sdp-standalone crash-input`.
Fix: use `find()`/`contains()` (or `at()`) for keys that may be absent. Kept out of `testsuite/` so it is not replayed as a seed.
