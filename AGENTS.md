# Development preferences

When redesigning a shared library, prefer the clearest context-aware public API over compatibility wrappers for old call shapes. Update dependent projects together when needed, and keep vendor-specific protocol details outside reusable transport/parsing packages. The user explicitly approved breaking old APIs in this situation.

When integrating sibling libraries such as ../tinymenu and ../tinybutton, record concrete upstream API and developer-experience findings in docs/upstream-feedback.md and briefly report new findings to the user. Distinguish confirmed defects from design tradeoffs or suggestions, and include the trigger, source evidence or a minimal reproduction, the local workaround, and a proposed upstream improvement. Do not invent findings or modify unrelated upstream work.
