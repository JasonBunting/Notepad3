# Native Mermaid Rendering Integration

To complement the proposed MD4C and litehtml Markdown preview implementation, investigate integrating a native, Rust-based Mermaid renderer directly into Notepad3. The objective is to support Mermaid diagrams without introducing JavaScript, a browser engine, an external executable, or a separately installed runtime.

## Candidate libraries

The following open-source projects warrant investigation:

- **[Merman](https://github.com/Latias94/merman)** — Broad diagram coverage, prioritizes Mermaid.js compatibility, and is used by the Zed editor. MIT/Apache 2.0 licensed.
- **[mermaid-rs-renderer](https://github.com/1jehuang/mermaid-rs-renderer)** — Supports SVG, PNG, and native vector drawing commands through its optional `scene` feature.

Prioritize these two candidates, but do not assume either is necessarily the best fit without evaluating its dependencies, performance, and compatibility.

## Proposed architecture

```text
Markdown source
      |
     MD4C
      |
      +---------------------+
      |                     |
 Ordinary Markdown    Mermaid code blocks
      |                     |
      |              Native Rust renderer
      |                     |
      |                 SVG / PNG
      |                     |
      +---------------------+
                |
         litehtml preview
                |
       Native Windows UI
```

During Markdown processing, intercept fenced code blocks identified by the `mermaid` language identifier. Pass their contents to the native Mermaid renderer and incorporate the resulting graphical representation into the HTML supplied to litehtml.

## Rust/C++ interoperability

Prefer compiling the selected Rust renderer into a static library, linked directly into Notepad3.

Expose a minimal C-compatible API through Rust's FFI capabilities, providing:

- Diagram rendering.
- Rendering error reporting.
- Explicit memory ownership and resource cleanup.
- Optional rendering configuration, including theme and scaling.

The implementation should not require spawning subprocesses, maintaining temporary files, or distributing a separate Rust runtime.

## Rendering considerations

PNG would likely provide the simplest initial integration, assuming the litehtml drawing backend supports loading images from memory.

SVG is preferable in the longer term because it provides resolution-independent rendering, particularly when zooming, resizing the preview pane, or using high-DPI displays. However, SVG would require a compatible rendering backend.

Consider direct vector rendering if the selected library provides a sufficiently accessible representation and doing so would reduce overall complexity or dependencies.

Cache rendered diagrams based on their source content and rendering configuration to avoid unnecessary processing during live Markdown editing.

Malformed or unsupported Mermaid syntax should produce a localized, informative error within the preview rather than disrupt rendering of the entire document.

## Evaluation criteria

Before committing to an implementation, investigate:

- Mermaid syntax compatibility and supported diagram types.
- Transitive dependencies.
- Incremental executable size.
- CPU and memory consumption.
- Static linking compatibility with the existing Windows/MSVC build toolchain.
- Licensing requirements.
- Dark-mode and theme support.
- Integration complexity and long-term maintainability.

## Guiding principle

Preserve Notepad3's lightweight, native architecture. Mermaid support should be a self-contained extension of the Markdown rendering pipeline, not a justification for introducing a heavyweight rendering framework.

The proposed architecture is preliminary. The candidate libraries' actual build footprint, interoperability, and performance have not yet been verified.