# **********************************************************************
# Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
# All rights reserved.
#
# For the licensing terms see LICENSE.
# **********************************************************************
"""DatumToolTip.py -- the hint shown when the pointer rests on a widget of the Python front ends of Datum
(RunDatum.py, BuildDatum.py, the Filters pane, the task window, ParticleDbEditor.py).

The hint is drawn on a small canvas, light text on a dark background. A canvas draws its shapes and texts in the
colours given, whatever the theme of the system; a Label does not on macOS, where it may keep the background of the
theme and draw its text in another colour (the text was invisible: white on pale yellow, or dark on dark).

Usage:  ToolTip(widget, "What the widget does")    (or tip(widget, text), which returns the widget)
"""

import tkinter as tk

#: colours of the hints, independent of the system theme (light or dark)
BACKGROUND, FOREGROUND, BORDER = "#323236", "#f2f2f2", "#6e6e73"
#: margin around the text (pixels)
PAD = 6
#: delay before the hint appears (ms) and width beyond which its text wraps (pixels)
DELAY, WRAP = 600, 420


class ToolTip:
    """Text shown when the pointer rests on a widget; hidden when it leaves or when the widget is clicked."""

    def __init__(self, widget, text):
        self.widget, self.text, self.window, self.job = widget, text, None, None
        widget.bind("<Enter>", self._schedule, add="+")
        widget.bind("<Leave>", self._hide, add="+")
        widget.bind("<ButtonPress>", self._hide, add="+")
        widget.bind("<Destroy>", self._hide, add="+")

    def set_text(self, text):
        self.text = text

    def _schedule(self, _event=None):
        self._cancel()
        self.job = self.widget.after(DELAY, self._show)

    def _cancel(self):
        if self.job:
            try:
                self.widget.after_cancel(self.job)
            except tk.TclError:
                pass
            self.job = None

    def _show(self):
        self.job = None
        if self.window or not self.text:
            return
        try:
            self.window = tw = tk.Toplevel(self.widget)
            tw.withdraw()                        # built hidden, shown once drawn (macOS left it blank otherwise)
            tw.wm_overrideredirect(True)
            if tw._windowingsystem == "aqua":    # a macOS help tag: drawn by the system, never takes the focus
                try:
                    tw.tk.call("::tk::unsupported::MacWindowStyle", "style", tw._w, "help", "noActivates")
                except tk.TclError:
                    pass
            tw.configure(background=BACKGROUND)
            canvas = tk.Canvas(tw, background=BACKGROUND, highlightthickness=0, borderwidth=0)
            text = canvas.create_text(PAD, PAD - 2, text=self.text, anchor="nw", justify=tk.LEFT, width=WRAP,
                                      fill=FOREGROUND, font="TkTooltipFont")
            x0, y0, x1, y1 = canvas.bbox(text)
            w, h = x1 + PAD, y1 + PAD - 2
            canvas.configure(width=w, height=h)
            canvas.tag_lower(canvas.create_rectangle(0, 0, w - 1, h - 1, fill=BACKGROUND, outline=BORDER))
            canvas.pack()
            x = self.widget.winfo_rootx() + 12
            y = self.widget.winfo_rooty() + self.widget.winfo_height() + 4
            tw.wm_geometry("%dx%d+%d+%d" % (w, h, x, y))
            tw.update_idletasks()
            tw.deiconify()
            try:
                tw.wm_attributes("-topmost", True)
            except tk.TclError:
                pass
            tw.lift()
            tw.update_idletasks()
        except tk.TclError:              # the widget was destroyed meanwhile
            self.window = None

    def _hide(self, _event=None):
        self._cancel()
        if self.window:
            try:
                self.window.destroy()
            except tk.TclError:
                pass
            self.window = None


def tip(widget, text):
    """Give widget a hint; returns the widget (for chaining with pack() or grid())."""
    ToolTip(widget, text)
    return widget


if __name__ == "__main__":       # python3 DatumToolTip.py: rest the pointer on the buttons to see their hints
    from tkinter import ttk
    root = tk.Tk()
    root.title("Datum hints")
    for text in ("Light text on a dark box", "A longer hint that wraps over several lines, to check the wrapping "
                 "of the text and the size of the box around it"):
        b = ttk.Button(root, text="Rest the pointer here")
        b.pack(padx=40, pady=12)
        ToolTip(b, text)
    root.mainloop()
