//! Raw FFI bindings to libdiadraw's C ABI (`src/capi/include/diadraw/diadraw.h`), ABI version 2.
//!
//! Every pointer this library returns is owned by the caller and released with
//! [`dd_string_free`] (strings and byte buffers) or [`dd_document_free`] (documents). The core
//! keeps caches without locks, so call it from one thread at a time. Use the `diadraw` crate for a
//! safe API.

#![allow(non_camel_case_types)]
// In rustdoc only (npm run docs:rust), not in a build or in clippy.
#![cfg_attr(doc, warn(missing_docs))]

use std::os::raw::{c_char, c_int};

/// The ABI version these declarations describe; `dd_abi_version()` must be at least this.
pub const DD_ABI_VERSION: c_int = 2;

/// An editable model with undo history.
#[repr(C)]
pub struct dd_document {
    _private: [u8; 0],
    _not_send_sync: std::marker::PhantomData<(*mut u8, std::marker::PhantomPinned)>,
}

/// What a call came to: one of the values below.
pub type dd_status = c_int;
/// It worked.
pub const DD_OK: dd_status = 0;
/// Such as a NULL argument, malformed JSON, an unknown format or a scale out of range.
pub const DD_INVALID_ARGUMENT: dd_status = 1;
/// Well-formed, but the model refused it, as for a duplicate id, or the source has errors.
pub const DD_REJECTED: dd_status = 2;
/// There is no such view.
pub const DD_NOT_FOUND: dd_status = 3;
/// Since ABI 2: this build cannot do it, as PNG without its backend.
pub const DD_UNSUPPORTED: dd_status = 4;
/// Since ABI 2: the core failed, as for a view it could not draw or when out of memory.
pub const DD_FAILED: dd_status = 5;

/// An output format of [`dd_render`]: one of the values below.
pub type dd_format = c_int;
/// One view as SVG.
pub const DD_FORMAT_SVG: dd_format = 0;
/// One view as PNG.
pub const DD_FORMAT_PNG: dd_format = 1;
/// One view as PDF.
pub const DD_FORMAT_PDF: dd_format = 2;
/// draw.io XML, one page per view.
pub const DD_FORMAT_DRAWIO: dd_format = 3;
/// BPMN 2.0 XML, one diagram per view.
pub const DD_FORMAT_BPMN: dd_format = 4;

extern "C" {
    // ── ABI 1 ──
    /// The library's version, such as `0.0.1`. Static storage; do not free it.
    pub fn dd_version() -> *const c_char;
    /// The ABI version the library was built with, to compare with [`DD_ABI_VERSION`].
    pub fn dd_abi_version() -> c_int;
    /// Frees a string or a byte buffer the library returned; NULL does nothing.
    pub fn dd_string_free(s: *mut c_char);

    /// A document with an empty model.
    pub fn dd_document_new() -> *mut dd_document;
    /// A document from model JSON; NULL on error.
    pub fn dd_document_from_json(
        model_json: *const c_char,
        error: *mut *mut c_char,
    ) -> *mut dd_document;
    /// Frees a document; NULL does nothing.
    pub fn dd_document_free(doc: *mut dd_document);
    /// Applies one operation, given as JSON.
    pub fn dd_document_apply(
        doc: *mut dd_document,
        operation_json: *const c_char,
        error: *mut *mut c_char,
    ) -> dd_status;
    /// Undoes the last operation; 1 when something changed, 0 otherwise.
    pub fn dd_document_undo(doc: *mut dd_document) -> c_int;
    /// Redoes the last operation undone; 1 when something changed, 0 otherwise.
    pub fn dd_document_redo(doc: *mut dd_document) -> c_int;
    /// 1 when there is something to undo, 0 otherwise.
    pub fn dd_document_can_undo(doc: *const dd_document) -> c_int;
    /// 1 when there is something to redo, 0 otherwise.
    pub fn dd_document_can_redo(doc: *const dd_document) -> c_int;
    /// The model as JSON.
    pub fn dd_document_model_json(doc: *const dd_document) -> *mut c_char;
    /// The elements, relationships and groups a view shows, as JSON; NULL on error.
    pub fn dd_document_resolve_view_json(
        doc: *const dd_document,
        view_id: *const c_char,
        error: *mut *mut c_char,
    ) -> *mut c_char;

    // ── ABI 2 ──
    /// Parses DSL source: `{ model, diagnostics, sourceMap, operations }` as JSON.
    pub fn dd_parse_json(source: *const c_char) -> *mut c_char;
    /// Checks DSL source as `diadraw check` does: `{ errors, diagnostics, warnings }` as JSON.
    ///
    /// `file` is where the document lives, for its libraries; it need not exist, and NULL leaves only
    /// the built-in libraries and the stencil sets of draw.io.
    pub fn dd_check_json(source: *const c_char, file: *const c_char) -> *mut c_char;
    /// Canonical source for DSL source, as `diadraw format`; NULL when it has errors.
    pub fn dd_format_source(source: *const c_char, error: *mut *mut c_char) -> *mut c_char;
    /// Canonical source for model JSON; NULL on error.
    pub fn dd_print_model(model_json: *const c_char, error: *mut *mut c_char) -> *mut c_char;
    /// A document from DSL source; NULL when it has errors, with them in `*error`, one per line.
    pub fn dd_document_from_source(
        source: *const c_char,
        error: *mut *mut c_char,
    ) -> *mut dd_document;
    /// The document's model as canonical DSL source; NULL when `doc` is NULL.
    pub fn dd_document_source(doc: *const dd_document) -> *mut c_char;
    /// Lays out a view and returns its boxes and lines as JSON; NULL on error. With `view_id` NULL it
    /// is the first view, or the default view of a document without views.
    ///
    /// `file` is as for [`dd_check_json`].
    pub fn dd_layout_json(
        source: *const c_char,
        file: *const c_char,
        view_id: *const c_char,
        error: *mut *mut c_char,
    ) -> *mut c_char;
    /// Renders DSL source into `*out`, `*out_len` bytes to free with [`dd_string_free`].
    ///
    /// SVG, PNG and PDF draw one view, the first one when `view_id` is NULL. draw.io and BPMN write
    /// that view, or every view when it is NULL. `scale` is the PNG pixel density, at most 8; 0 or
    /// less means 2. `file` is as for [`dd_check_json`].
    pub fn dd_render(
        source: *const c_char,
        file: *const c_char,
        view_id: *const c_char,
        format: dd_format,
        scale: f64,
        out: *mut *mut c_char,
        out_len: *mut usize,
        error: *mut *mut c_char,
    ) -> dd_status;
    /// Imports a diagram in another format: `{ source, model, report }` as JSON; NULL on error.
    ///
    /// `format` is `mermaid`, `plantuml`, `structurizr`, `drawio`, `bpmn`, `dmn` or `cmmn`, or NULL
    /// to tell from `file` and the data. Includes are read from disk only when `file` is given:
    /// pass NULL for data from an untrusted source. `keep_geometry` other than 0 keeps the
    /// positions of formats that have them.
    pub fn dd_import_json(
        data: *const c_char,
        file: *const c_char,
        format: *const c_char,
        keep_geometry: c_int,
        error: *mut *mut c_char,
    ) -> *mut c_char;
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn abi_matches() {
        assert!(unsafe { dd_abi_version() } >= DD_ABI_VERSION);
    }
}
