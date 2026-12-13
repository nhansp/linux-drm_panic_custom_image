# Known limits

| Limit | What happens |
|---|---|
| Rotated screens | drm_panic doesn't know about screen rotation. On a panel that is mounted sideways, as in some tablets, the whole panic screen comes out sideways. The unpatched panic screen behaves the same way. |
| Compressed Intel framebuffers | If i915 can't turn off a framebuffer's compression at panic time, the whole panic screen comes out garbled, text included. That's unpatched behaviour as well, and the tests don't cover it. |
| What the tests can't see | They check the drawing code, not real hardware. Cache flushes, real video memory and register timing are beyond what they can catch. |
