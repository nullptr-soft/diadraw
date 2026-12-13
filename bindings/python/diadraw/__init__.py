"""DiaDraw for Python: parse, check, format, render and import diagrams with the DiaDraw core.

>>> import diadraw
>>> svg = diadraw.render('model { a = system "A"\\n b = system "B"\\n a -> b "uses" }')

Models, operations and resolved views are plain dicts and lists in the shape of DiaDraw's model
JSON. Problems in a document raise :class:`DiaDrawError` (a ``ValueError``) whose
``diagnostics`` say where; what the command line prints as warnings is issued as
:class:`DiaDrawWarning` through the :mod:`warnings` module.
"""

from ._core import (
    Diagnostic,
    DiaDrawError,
    DiaDrawWarning,
    Document,
    check,
    format,
    highlight,
    import_diagram,
    parse,
    print_model,
    render,
    update_source,
    version,
)

__version__: str = version()

__all__ = [
    "Diagnostic",
    "DiaDrawError",
    "DiaDrawWarning",
    "Document",
    "__version__",
    "check",
    "format",
    "highlight",
    "import_diagram",
    "parse",
    "print_model",
    "render",
    "update_source",
    "version",
]
