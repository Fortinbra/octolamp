---
name: "captive-portal-mode-acceptance"
description: "Review embedded captive-portal animation selection so defaults, persistence, and failure paths are explicit."
domain: "testing"
confidence: "high"
source: "earned"
---

## Context
Use this when firmware adds a user-facing configuration flow that selects runtime animation modes over Wi-Fi or a captive portal. It applies especially when the current runtime has a single hard-coded animation path and connectivity is being introduced behind a stub seam.

## Patterns
- For lwIP raw-API HTTP panic work, review `accept`, `recv`, `sent`, `poll`, `err`, and the shared close helper as one lifecycle, not as isolated callbacks.
- Require explicit proof that every received `pbuf` is freed exactly once and every HTTP connection slot is released exactly once, even on malformed requests, short writes, poll timeout, remote close, and abort paths.
- In an lwIP `recv` callback, once the code has called `tcp_recved()` and `pbuf_free()` on the inbound request, any graceful teardown path must return `ERR_OK` rather than `ERR_BUF`/other retry-style errors; only an actual `tcp_abort()` path should return `ERR_ABRT`.
- Require a terminal-path guard or equivalent reasoning whenever a fix can tear a connection down from more than one callback; `recv`, `sent`, `poll`, and `err` must not be able to race the same slot into double release or stale reuse.
- Treat repeated `GET /` logs with healthy heartbeat/DHCP/DNS as stage-separation evidence only; they do not prove the portal response finished or that a real phone accepted it.
- For portal-visibility fixes, require hardware proof of a browser-accepted transaction: the phone must visibly render the page or equivalent packet/log evidence must show full HTTP status line + headers + body delivered, final ACK progression, and orderly close after the last acknowledged byte.
- For Pico captive portals aimed at real phones, prefer a conservative HTTP response shape: small HTML, explicit `Content-Length`, no-cache headers, and `Connection: close` over richer pages or extra protocol features.
- If the implementation tracks queued-versus-sent bytes (for example `queued_length` / `sent_length`), require reviewer-visible evidence that the acknowledged count reaches the prepared response length before the slot is released.
- Define the pre-portal default: what animation runs before networking is ready or before the user makes a choice.
- Match boot-path claims to init order: if connectivity starts before LED initialization, do not claim the default animation is already rendering during Wi-Fi bring-up unless the code actually renders it.
- If the product promise says the default animation is visible during bring-up, render the first default frame before calling connectivity startup and resume the animation loop from the next phase.
- Require a single source of truth for the active animation mode so `app`, `connectivity`, and LED rendering do not disagree.
- Generate the portal's selectable mode list from the shared animation-mode registry so the UI cannot drift from what the firmware can actually render.
- Keep any portal-facing labels or descriptions in that same registry so new firmware-supported modes surface cleanly without a second HTML-only metadata table.
- Prefer mobile-friendly native form controls (for example, radio-card layouts) with small inline CSS over JavaScript-heavy setup UI.
- Test invalid, missing, stale, and unapplied selections explicitly; every one needs a deterministic fallback.
- Make persistence semantics testable: either selection survives reboot or it does not, but the implementation and UX must say which.
- For Wi-Fi onboarding portals, separate these states in both code and UX: credentials accepted, credentials persisted, association in progress, DHCP lease acquired, and fallback-to-portal after failure.
- Do not treat Wi-Fi link join as DHCP success; approval needs a real non-zero local-network IP and a distinct DHCP-timeout path.
- On Pico W / RM2 firmware, prefer `cyw43_tcpip_link_status(..., CYW43_ITF_STA)` over the join-only status helper when the product promise depends on having a real address.
- If the portal is the only human-facing setup surface, keep an HTTP status page reachable long enough to show the handoff outcome (`saved`, `connecting`, `connected at <ip>`, `failed`) before tearing the setup AP down.
- Treat restart and power-loss behavior as first-class acceptance criteria: saved credentials must either survive both or the product must explicitly say they do not.
- Require reviewer evidence for the actual local-network address on success; "connected" without a DHCP-assigned IP is not a complete success case.
- If USB/UART stdio is off by default, serial `printf` logs do not satisfy human-facing outcome-text requirements; the review must find visible status in the real user path.
- Test replacement and clearing rules for persisted credentials so new submissions do not leave stale SSID/password data half-active.
- Distinguish "query parameter omitted" from "query parameter submitted as an empty string" for credential forms; empty password can be a legitimate request to clear a saved WPA2 key and join an open network with the same SSID.
- Force explicit failure messaging for auth failure, AP not found, timeout, and DHCP failure; every one must tell the user whether the lamp reverted to captive portal and how to retry.
- Verify the portal lists only supported modes and reflects the current active mode without implying a change that was not successfully applied.
- Mirror the same operational-truth fields on both the selection page and the apply-result page: active mode, source of that mode, and what reboot/reset does next.
- For portal "polish" changes, protect the debugging text first: active mode, mode source, and reboot/runtime-only semantics must remain obvious after styling.
- Treat fixed response buffers as an acceptance criterion when HTML is assembled inline; richer markup or CSS must not overflow the portal page or result pages.
- If the symptom appears at client association time (AP visible, client joins, portal never loads), review DHCP and DNS before reviewing HTML polish or form handlers.
- On lwIP-based captive portals, do not trust raw `ip_addr_t.addr` or `ip4_addr_get_u32(...)` memory copies as proof of correct on-the-wire address bytes; acceptance needs an actual client lease in the expected AP subnet and DNS redirection to the AP address.
- Make "association does not kill runtime" a first-class acceptance check: LED animation should continue, the AP should stay visible, and a second join attempt should still reach the portal without a board reset.
- For multi-kilobyte portal pages on lwIP, track queued bytes separately from acknowledged bytes and stream the response within `tcp_sndbuf` / MSS limits; a single large `tcp_write()` is not a safe assumption on Pico W / RM2 firmware.
- After queueing the first portal response bytes, call `tcp_output()` so captive-portal probes are not left waiting on buffered data that never gets pushed promptly.
- Do not let the HTTP poll timeout close a connection that still has a response in flight; keep the socket alive until `sent_length` reaches `Content-Length`, and use poll only to retry unsent chunks or reap truly idle clients.
- When assembling DNS replies in a fixed packet buffer, validate there is still room for the full answer record after the variable-length question before appending it.
- With `pico_cyw43_arch_lwip_threadsafe_background`, remember raw lwIP callbacks run in low-priority IRQ context; keep DHCP/DNS/HTTP callbacks small and avoid large heap allocations, `printf`, multi-kilobyte HTML assembly, or any flash write path there. If the symptom starts exactly when a client associates, treat heavy callback work as a first-class suspect.
- If the same association-time symptom survives a targeted reflash, tighten the review gate: require proof of which stage changed (reset, main loop, DHCP, DNS, then HTTP) before approving another explanation.
- Treat "board is not resetting" as an explicit acceptance item: require a stable boot/session marker or reset-cause evidence that stays constant across the client join attempt.
- Treat "app loop is not wedging" as an explicit acceptance item: require visible animation or another monotonic heartbeat to continue through association and still allow a second join attempt without power-cycling.
- For association-time failures, require client-visible DHCP and DNS proof before reviewing portal HTML: a real `192.168.4.x` lease plus DNS redirection to `192.168.4.1` or equivalent packet capture.
- Reject speculative HTTP-only fixes once `tcp_output()` is already present in the code and the hardware symptom is unchanged.
- On `pico_cyw43_arch_lwip_threadsafe_background`, remember that lwIP callbacks run in low-priority IRQ context; keep callback work and callback-owned state small, explicit, and boring.
- Treat multi-kilobyte per-connection HTTP state as a platform risk on Pico captive portals, especially when the page body is pre-rendered into a per-client buffer rather than streamed from shared storage.
- Check `PICO_MALLOC_PANIC` before treating a `calloc`/`malloc` site as recoverable. The Pico SDK default is panic-on-OOM, so callback-path allocations can reboot or freeze the board instead of returning `NULL`.
- For association-time crash hardening, prefer a fixed static HTTP connection pool with an explicit low connection limit over heap allocation inside `tcp_accept`; deterministic backpressure is safer than letting captive-portal probe bursts compete for RAM.

## Examples
- `firmware\src\connectivity\connectivity.c`: `octolamp_connectivity_http_server_recv()`, `octolamp_connectivity_http_server_sent()`, `octolamp_connectivity_http_server_err()`, and `octolamp_connectivity_close_http_connection()` must agree on who frees the request `pbuf`, who clears callbacks, and who finally releases the static connection slot.
- `firmware\src\connectivity\connectivity.c` plus `firmware\src\app.c`: if logs show repeated `GET /` while app heartbeats continue, that only proves the board is alive through HTTP request intake; approval still needs proof that the same session reaches complete response delivery and visible portal render on the phone.
- `firmware\src\app.c`: today the app loop directly renders one animation, so any selectable mode feature must make that ownership change explicit.
- `firmware\src\app.c` plus `firmware\README.md`: if README says the compiled default keeps rendering before Wi-Fi is ready, the app startup order must show LED initialization and rendering happening during that window instead of only after connectivity setup returns.
- `firmware\src\app.c` plus `firmware\src\connectivity\connectivity.c`: a startup log claiming the default is active during captive-portal bring-up is only trustworthy after `octolamp_led_strip_render_animation(..., 0u)` and `octolamp_led_strip_show()` happen before `octolamp_connectivity_init()`.
- `firmware\src\connectivity\connectivity.c` and `firmware\include\octolamp\connectivity.h`: connectivity currently exposes only a disabled stub, so reviewers should expect startup and failure behavior to be newly defined rather than inherited.
- `firmware\src\connectivity\connectivity.c`: when AP and STA coexist during onboarding, read the STA IP from `cyw43_state.netif[CYW43_ITF_STA]`; the AP address is not evidence that local-network DHCP finished.
- `firmware\src\led\led_strip.c` and `firmware\include\octolamp\led_strip.h`: each user-visible mode should have a clear rendering seam and acceptance checks tied to visible output.
- `firmware\include\octolamp\animation_mode.h` and `firmware\src\animation\animation_mode.c`: if the portal shows per-mode descriptive copy, that copy should live beside the shared mode registry instead of in `connectivity.c`.
- `firmware\src\connectivity\connectivity.c`: portal HTML is built with `octolamp_connectivity_appendf()` into fixed `OCTOLAMP_CONNECTIVITY_RESPONSE_BODY_LENGTH` storage, so any aesthetics pass needs an explicit size and failure-path review.
- `firmware\src\connectivity\connectivity.c`: `octolamp_connectivity_write_response()` should stream large HTML pages in multiple writes, update queued-versus-sent offsets explicitly, and call `tcp_output()` after queueing data so phone captive-portal checks see bytes immediately.
- `firmware\src\connectivity\connectivity.c`: when the response is fully acknowledged, retry `tcp_close()` on later `sent`/`poll` callbacks if lwIP returns `ERR_MEM`; aborting immediately is too harsh for captive-browser compatibility work.
- `firmware\CMakeLists.txt` plus `firmware\src\connectivity\connectivity.c`: when the firmware links `pico_cyw43_arch_lwip_threadsafe_background`, HTTP accept/recv/sent paths should not allocate ~6 KB request state and format large portal pages directly inside lwIP callback flow without first justifying that IRQ-context work.
- `firmware\src\connectivity\connectivity.c` plus `firmware\src\app.c` plus `firmware\README.md`: if connection results only appear through `printf`, but stdio is disabled in normal builds, reviewers should reject any claim that users receive explicit connection outcome text.
- `firmware\src\connectivity\dhcpserver.c` and `firmware\src\connectivity\dnsserver.c`: if the AP advertises but captive-portal onboarding dies immediately after association, inspect how DHCP and DNS responses serialize IP bytes before blaming the HTTP page.
- `firmware\src\connectivity\dhcpserver.c`: `memcpy(&message.yiaddr, &ip4_addr_get_u32(ip_2_ip4(&server->ip)), 4u)` and the matching DHCP option writes are code-review smoke because raw lwIP address storage is not by itself proof of correct wire-order bytes.
- `firmware\src\connectivity\dnsserver.c`: `memcpy(answer, &server->ip.addr, 4u)` is the same reviewer trap for DNS A-record replies; acceptance still needs real client-visible `192.168.4.1`.
- `firmware\src\connectivity\dnsserver.c`: the 300-byte stack buffer needs a final bounds check before writing the 16-byte A-record tail, because captive-portal probes can bring long DNS questions before the user ever loads `/`.
- `firmware\src\connectivity\connectivity.c`: `octolamp_http_connection_state_t` currently carries about 5.9 KB per client (`request[512]`, `headers[256]`, `body[5120]`) and is allocated with `calloc` in `octolamp_connectivity_http_server_accept()`. On Pico SDK builds where `PICO_MALLOC_PANIC` stays at its default, that is a panic surface, not graceful backpressure.
- `firmware\src\connectivity\connectivity.c`: hardening this path by reserving a tiny static pool of `octolamp_http_connection_state_t` slots removes heap allocation from accept-time lwIP callbacks while still allowing one or two parallel captive-portal probes.
- `C:\ws\pico-examples\pico_w\wifi\access_point\picow_access_point.c`: the SDK example also allocates per connection, but its state is only a few hundred bytes (`headers[128]`, `result[256]`), which is the scale to compare against before approving a richer captive portal.

## Anti-Patterns
- Freeing a received `pbuf` and then taking another teardown path that can cause lwIP or a sibling callback to touch the same ownership chain again without explicit proof that the second path is impossible.
- Freeing a received `pbuf` in `recv` and then returning `ERR_BUF` or another non-`ERR_OK` status from a graceful close path; that violates lwIP raw callback ownership and can reproduce `pbuf_free: p->ref > 0`.
- Releasing a static HTTP connection slot immediately after one callback closes the PCB when another callback can still arrive on the same logical connection and observe reset or reused state.
- Approving a portal-visibility patch because the logs show repeated `GET /` while the real phone still never displays the page.
- Treating the portal UI as proof that selection works end to end.
- Treating a captive-portal form submission as proof that home-network onboarding worked end to end.
- Treating `CYW43_LINK_JOIN` or equivalent association state as proof that DHCP finished.
- Dropping the setup surface the instant DHCP succeeds, before the user ever sees the assigned local-network IP.
- Documenting a comforting startup story that the boot sequence does not actually implement.
- Letting reboot behavior depend on incidental static initialization or RAM leftovers.
- Accepting an enum or query parameter addition without checking unsupported values and fallback behavior.
- Hard-coding a stale portal mode list or descriptive copy in HTML after the registry becomes the source of truth.
- Mixing mode persistence, Wi-Fi join state, and rendering logic so future debugging requires tracing three modules at once.
- Accepting a prettier page that hides whether the current mode came from firmware default or a portal selection.
- Assuming HTML/CSS polish is low-risk when the portal response is composed into fixed-size buffers.
- Assuming a queued lwIP HTTP response will flush on its own fast enough for captive-portal probes, or that one `tcp_write()` can safely hold the whole page.
- Treating lwIP raw callbacks under `pico_cyw43_arch_lwip_threadsafe_background` like a normal application thread and doing heavyweight parsing, logging, allocation, or flash-adjacent work there.
- Approving "connected" copy that never proves station-mode DHCP success or hides the return path back to captive portal after failure.
- Counting disabled-by-default serial logs as acceptable user-facing provisioning feedback.
- Treating `password=` as equivalent to "no password field provided"; that silently preserves stale credentials and breaks open-network reconfiguration on an unchanged SSID.
- Treating AP advertisement as proof that captive-portal onboarding works; association-time DHCP/DNS failure can still make the portal unreachable.
- Copying lwIP address storage straight into DHCP or DNS payload bytes and assuming the client will see the intended address on the wire.
- Appending a DNS answer into a fixed stack buffer without first proving the parsed question left enough space for the reply record.
- Approving another patch for the same hardware symptom without fresh evidence that rules out reset, app-loop wedge, DHCP failure, and DNS failure first.
- Allocating a multi-kilobyte response body per accepted TCP client in the lwIP callback path and assuming an allocation failure will quietly return `NULL` instead of panicking the firmware.
- Treating lwIP `accept` as a safe place for large dynamic allocation when a fixed pool or explicit connection cap would give the same user-facing behavior with less reset risk.
