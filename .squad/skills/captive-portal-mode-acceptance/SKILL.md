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
- When assembling DNS replies in a fixed packet buffer, validate there is still room for the full answer record after the variable-length question before appending it.

## Examples
- `firmware\src\app.c`: today the app loop directly renders one animation, so any selectable mode feature must make that ownership change explicit.
- `firmware\src\app.c` plus `firmware\README.md`: if README says the compiled default keeps rendering before Wi-Fi is ready, the app startup order must show LED initialization and rendering happening during that window instead of only after connectivity setup returns.
- `firmware\src\app.c` plus `firmware\src\connectivity\connectivity.c`: a startup log claiming the default is active during captive-portal bring-up is only trustworthy after `octolamp_led_strip_render_animation(..., 0u)` and `octolamp_led_strip_show()` happen before `octolamp_connectivity_init()`.
- `firmware\src\connectivity\connectivity.c` and `firmware\include\octolamp\connectivity.h`: connectivity currently exposes only a disabled stub, so reviewers should expect startup and failure behavior to be newly defined rather than inherited.
- `firmware\src\connectivity\connectivity.c`: when AP and STA coexist during onboarding, read the STA IP from `cyw43_state.netif[CYW43_ITF_STA]`; the AP address is not evidence that local-network DHCP finished.
- `firmware\src\led\led_strip.c` and `firmware\include\octolamp\led_strip.h`: each user-visible mode should have a clear rendering seam and acceptance checks tied to visible output.
- `firmware\include\octolamp\animation_mode.h` and `firmware\src\animation\animation_mode.c`: if the portal shows per-mode descriptive copy, that copy should live beside the shared mode registry instead of in `connectivity.c`.
- `firmware\src\connectivity\connectivity.c`: portal HTML is built with `octolamp_connectivity_appendf()` into fixed `OCTOLAMP_CONNECTIVITY_RESPONSE_BODY_LENGTH` storage, so any aesthetics pass needs an explicit size and failure-path review.
- `firmware\src\connectivity\connectivity.c`: `octolamp_connectivity_write_response()` should stream large HTML pages in multiple writes, update queued-versus-sent offsets explicitly, and call `tcp_output()` after queueing data so phone captive-portal checks see bytes immediately.
- `firmware\src\connectivity\connectivity.c` plus `firmware\src\app.c` plus `firmware\README.md`: if connection results only appear through `printf`, but stdio is disabled in normal builds, reviewers should reject any claim that users receive explicit connection outcome text.
- `firmware\src\connectivity\dhcpserver.c` and `firmware\src\connectivity\dnsserver.c`: if the AP advertises but captive-portal onboarding dies immediately after association, inspect how DHCP and DNS responses serialize IP bytes before blaming the HTTP page.
- `firmware\src\connectivity\dnsserver.c`: the 300-byte stack buffer needs a final bounds check before writing the 16-byte A-record tail, because captive-portal probes can bring long DNS questions before the user ever loads `/`.

## Anti-Patterns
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
- Approving "connected" copy that never proves station-mode DHCP success or hides the return path back to captive portal after failure.
- Counting disabled-by-default serial logs as acceptable user-facing provisioning feedback.
- Treating `password=` as equivalent to "no password field provided"; that silently preserves stale credentials and breaks open-network reconfiguration on an unchanged SSID.
- Treating AP advertisement as proof that captive-portal onboarding works; association-time DHCP/DNS failure can still make the portal unreachable.
- Copying lwIP address storage straight into DHCP or DNS payload bytes and assuming the client will see the intended address on the wire.
- Appending a DNS answer into a fixed stack buffer without first proving the parsed question left enough space for the reply record.
