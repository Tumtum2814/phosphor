# Provider PSRAM memory architecture (ESP32-S3 core 3.3.12)

## Build integration (required)

Add `-Wl,--wrap=esp_mbedtls_mem_calloc` to the firmware linker flags (Arduino `compiler.c.elf.extra_flags`). `ProviderMemory.cpp` supplies `__wrap_esp_mbedtls_mem_calloc`; its original-allocator reference intentionally requires the wrap flag. Do not change the installed SDK or disable certificate verification.

SDK evidence: installed `esp32s3-libs/3.3.12/qio_opi/include/sdkconfig.h` enables `CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC` and `CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM`. `include/freertos/esp_additions/include/freertos/idf_additions.h:259-291` explicitly documents `xTaskCreatePinnedToCoreWithCaps`: stack capabilities apply to the stack only, not the internal TCB. Stack sizes are bytes.

`lib/libmbedcrypto.a:platform.c.obj` references `esp_mbedtls_mem_calloc`, defined separately by `esp_mem.c.obj`. `tools/test_provider_memory_target.py` compiles the actual current NetworkApps/ProviderMemory translation units with existing Arduino target commands, then partially links the SDK's actual platform object with the wrapper. It asserts the `.data.mbedtls_calloc_func` relocation targets `__wrap_esp_mbedtls_mem_calloc`. This is real compiled-SDK relocation evidence, not a source-only macro assumption. `build.sh` includes the required linker flag. After a full build, `python3 tools/verify_provider_memory_elf.py` reads the **final ELF's initialized function pointer** and requires it to equal the wrapper address; this check passed for the integrated `services-dev` image.

## Placement and scope

- One serialized 16,384-byte HTTPS worker uses `MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT`; TCB and queue/mutex stay internal. Spotify/stock generations and cancellation remain intact.
- Slot storage, Engine, per-job Snapshot, and bounded 49,153-byte BodySink use explicit PSRAM-only allocation and fail visibly if unavailable. They cannot silently consume scarce internal heap.
- Only the bound HTTPS worker's mbedTLS allocations use the wrapper policy. Other tasks retain the original SDK allocator. Ownership is atomic; `bindTlsWorker()` checks interception with a real allocation before transport use.
- TLS calloc rejects zero/overflow, tries explicit PSRAM first, and may fall back internally only if the entire requested allocation fits a contiguous internal block and leaves 24,576 bytes free. This reserve protects Wi-Fi/task/control allocations; it is a policy floor, **not measured proof of hardware margin**. Concurrent unrelated allocations can still reduce RAM. The old impossible 48 KB-largest/90 KB-free gate is removed, not merely lowered while leaving TLS/internal stacks unchanged.
- At the reported 35,672-byte internal heap, a 16,384-byte TLS allocation succeeds from PSRAM; it cannot fall back internally. Small fallback allocations can consume only space above the reserve. No-PSRAM and startup allocation/task failure expose status snapshots without taking a null gate; partial resources are cleaned up.
- NVS persistence cannot run on the external HTTPS stack: Spotify refresh saves are joined on a temporary **6,144-byte INTERNAL-stack** task. Failure to allocate that task fails rotation; the engine's revision/CAS checks remain authoritative. It does not run a second provider transport or replace HTTPS with a gateway. No live task is killed.
- `NetworkClientSecure::useBuiltinCACertBundle()` and hostname-verified TLS remain unchanged. Cancellation is checked before and after the TLS handshake and before HTTP sends.

Ordinary `std::string`/ArduinoJson allocations in ProviderModels still use SDK malloc policy (large allocations normally go to PSRAM above the configured 4096-byte threshold); this change does not claim all STL allocations are custom-capability allocations. Extreme mid-response PSRAM exhaustion remains a hardware stress case. IntegrationConfig current/pending state and bounded credential/JSON buffers now allocate explicitly in PSRAM and fail closed if unavailable; see `INTEGRATIONS-SETUP.md`. The integrated image uses 126,704 bytes of static RAM; that is a linker total, **not a runtime free-heap measurement**.

## Executed checks

- Behavioral RED: external allocation initially returned null; observed-heap test asserted failure. GREEN: overflow-safe PSRAM-first/fallback policy passes under ASan/UBSan.
- Behavioral RED: actual embedded startup test found a leaked mutex on task-creation failure. GREEN: mutex/queue/engine/slot cleanup and no-null-gate error reads pass for task failure, mutex failure, and no external memory.
- `python3 tools/test_provider_memory_startup.py`: actual embedded startup branch executed with hardware doubles under ASan/UBSan.
- `python3 tools/test_provider_memory_target.py`: actual two ESP32 translation units compile; actual SDK allocator relocation verified.
- `bash tools/test_provider_apps.sh`: model, engine, lifecycle/cancellation, and 44 C++ framebuffer fixtures pass (not live APIs/TLS).
- Object size comparison before/after: NetworkApps BSS 4674 -> 22 bytes; ProviderMemory adds 5 bytes. The 16 KB worker stack no longer requires internal RAM. Full firmware totals depend on sibling changes.

## Remaining physical validation

No board was flashed and no credentials/accounts were accessed. Host fixtures and target linking do not prove TLS on the user's board. With the integrated build, measure internal free/largest/minimum, PSRAM free, provider and save-task stack high-water, verified Spotify/Alpaca handshake success, refresh persistence, cancel/config-change behavior during handshake, and repeated request/no-PSRAM/low-memory stress. The supplied 35,672/6,387,488-byte read-only board observation establishes the baseline, not a post-fix measurement.
