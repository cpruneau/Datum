# **********************************************************************
# Copyright (C) 2019-2026, Claude Pruneau, Victor Gonzalez, Oveis Sheibani
# All rights reserved.
#
# For the licensing terms see LICENSE.
# **********************************************************************
"""
RunDatumTaskDialog -- the window of a task of a RunDatum.py workflow.

Tabs:
  * General: name, report level, class, and the parameters of the task (the keys of its filters and histogram folders
    are written from the choices below, see RunDatumFilters);
  * Filters (tasks that use filters, efficiencies or smearers): for each kind the task supports, how many objects it
    uses and which ones, by name, among those of the library of the workflow (Filters pane); the particle efficiencies
    and smearers (read from the maps file of the workflow): none, one for all particles, or a grid of one per event
    filter and particle filter (rows and columns: the filters chosen above);
  * Histograms (analyzers): the run (fill the histograms, or compute the derived histograms from those of a fill run);
    for each list of folders (histograms, derived histograms; for pairs and singles of a pair analyzer), whether it is
    used, created by the run or imported from the input file of the job. The job writes the histograms of all its
    tasks to its output file: a folder per task, holding a folder per combination of the filters chosen,
    <event filter>_<particle filter>[_<particle filter 2>], with the histograms and the derived histograms. Then the
    binning of the folders: the same for all (the HISTOGRAM group of the task), or folder by folder, the parameters
    not set for a folder being those of the HISTOGRAM group.
Changes apply to the task at once; the problems of the task (RunDatumFilters.check_choices()) are listed at the bottom.
"""

import tkinter as tk
from tkinter import ttk

import RunDatumFilters as F
from RunDatumFiltersGui import ScrollFrame
from DatumToolTip import ToolTip

#: hints of the event settings of a task and of the flags of its lists of histogram folders
EVENT_FLAG_HINTS = {"USE": "The task analyzes the events (analyzers)",
                    "CREATE": "The task makes the events (generators, readers)",
                    "IMPORT": "Read the events from a file (directory and file name at the right)",
                    "EXPORT": "Write the events to a file (directory and file name at the right)"}
LIST_FLAG_HINTS = {"USE": "Use this list of histogram folders: one folder per combination of the filters chosen",
                   "CREATE": "Create the folders and fill them in this run",
                   "IMPORT": "Read the folders from the input file of the job (e.g. the output of a fill run)"}

#: Label of the default binning in the list of folders.
DEFAULT_ENTRY = "All folders (HISTOGRAM group)"


def general_parameters(task, templates):
    """Parameters of the General tab: all but the keys managed by RunDatumFilters, the settings of the lists of
    filters, efficiencies and smearers (FilterCreator creates, imports and exports them) and, for analyzers, the
    histogram groups (Histograms tab)."""
    analyzer = F.histogram_layout(task, templates) is not None
    return [p for p in task.params if not F.MANAGED_KEY.match(p.key) and not F.LIST_SETTING_KEY.match(p.key)
            and not (analyzer and (p.key.startswith("HISTOGRAM:") or _is_list_key(p.key)))]


def _is_list_key(key):
    return any(key.startswith("HISTOGRAM_%d:" % l) for l in (1, 2, 3, 4)) and not F.MANAGED_KEY.match(key)


class TaskDialog(tk.Toplevel):
    """Window of a task.
    @param task RunDatum.TaskConfig edited in place
    @param templates task templates; @param library RunDatumFilters.FilterLibrary of the workflow
    @param helpers {"valid_value", "partial_value", "severities"} of RunDatum.py
    @param rename called with (task, new name): None if renamed, else the reason it is not
    @param changed called after any change; @param show_filters called with a kind to show the Filters pane
    @param workflow returns the top-level tasks of the workflow, whose problems concern the task too (e.g. its events
    created by another task); by default the task alone"""

    def __init__(self, master, task, templates, library, helpers, rename, changed, show_filters, workflow=None):
        tk.Toplevel.__init__(self, master)
        self.workflow = workflow or (lambda: [task])
        self.task, self.templates, self.library = task, templates, library
        self.helpers, self.rename_task, self.changed, self.show_filters = helpers, rename, changed, show_filters
        self.minsize(820, 420)
        style = ttk.Style()
        style.configure("Invalid.TEntry", foreground="firebrick")
        style.configure("Invalid.TCombobox", foreground="firebrick")
        style.configure("Overridden.TLabel", font=("TkDefaultFont", 11, "bold"))
        # the bar of the Close button is packed first, at the bottom: it keeps its place when the window is shorter
        # than its content (the notebook shrinks; the parameters scroll)
        bottom = ttk.Frame(self, padding=(8, 4, 8, 8))
        bottom.pack(side=tk.BOTTOM, fill=tk.X)
        ToolTip(ttk.Button(bottom, text="Close", command=self.destroy),
                "Close this window; the changes are kept in the workflow").widget.pack(side=tk.RIGHT)
        self.problems = tk.StringVar(self)
        ttk.Label(bottom, textvariable=self.problems, foreground="firebrick", justify=tk.LEFT,
                  wraplength=860).pack(side=tk.LEFT, fill=tk.X, expand=True)
        self.notebook = ttk.Notebook(self, padding=4)
        self.notebook.pack(fill=tk.BOTH, expand=True, padx=6, pady=(6, 0))
        self.layout = F.histogram_layout(task, templates)
        self.kinds = F.task_kinds(task, templates)
        self.general = ttk.Frame(self.notebook, padding=6)
        self.notebook.add(self.general, text="General")
        self.filters_box = self.histograms_tab = None
        if self.layout:
            self.histograms_tab = ttk.Frame(self.notebook, padding=6)
            self.notebook.add(self.histograms_tab, text="Histograms")
        self._names = None
        self._make_general()
        self.refresh()
        self._fit_to_screen()

    def _fit_to_screen(self):
        """Size the window to its content (at least 1040 x 520), within the screen."""
        self.update_idletasks()
        width = min(max(self.winfo_reqwidth(), 1040), self.winfo_screenwidth() - 40)
        height = min(max(self.winfo_reqheight(), 520), self.winfo_screenheight() - 100)
        self.geometry("%dx%d" % (width, height))

    # -------------------------------------------------------------------------------------------------- common
    def refresh(self):
        """Remake the parts that depend on the library and the choices (Filters, Histograms) and the title."""
        self.title("Datum Workflow — task %s (%s)" % (self.task.name, self.task.cls))
        self._names = {k: self.library.names(k) for k in F.KINDS}
        if self.filters_box is not None:
            self._make_filters()
        if self.histograms_tab is not None:
            self._make_histograms()
        self._update_problems()

    def library_changed(self):
        """Called when the library changed: remake the menus if the names changed."""
        if self._names != {k: self.library.names(k) for k in F.KINDS}:
            self.refresh()
        else:
            self._update_problems()

    def _update_problems(self):
        errors = F.check_choices(self.workflow(), self.library, self.templates)
        mine = [e for e in errors if ("Task %s " % self.task.name) in e or ("Task %s:" % self.task.name) in e]
        more = "\n(and %d more)" % (len(mine) - 4) if len(mine) > 4 else ""
        self.problems.set("\n".join(mine[:4]) + more)

    def _changed(self):
        self._update_problems()
        self.changed()

    def _param_row(self, parent, row, p, label=None):
        """Label and editor of a parameter (true/false menu for booleans, numbers checked as typed)."""
        valid, partial = self.helpers["valid_value"], self.helpers["partial_value"]
        ttk.Label(parent, text=label or "%s  (%s)" % (p.key, p.type)).grid(row=row, column=0, sticky="w",
                                                                          padx=(0, 8), pady=1)
        var = tk.StringVar(self, value=p.value)
        if p.type == "bool":
            widget = ttk.Combobox(parent, textvariable=var, values=("true", "false"), state="readonly", width=8)
            widget.grid(row=row, column=1, sticky="w", pady=1)
        else:
            widget = ttk.Entry(parent, textvariable=var)
            if p.type in ("int", "long", "double"):
                check = (parent.register(lambda text, t=p.type: partial(t, text)), "%P")
                widget.configure(validate="key", validatecommand=check, width=18)
                widget.grid(row=row, column=1, sticky="w", pady=1)
            else:
                widget.grid(row=row, column=1, sticky="ew", pady=1)
        p.widget_var = var

        def changed(*_args):
            if p.value != var.get():
                p.value = var.get()
                self._changed()
            if p.type != "bool":
                widget.configure(style="TEntry" if valid(p.type, p.value) else "Invalid.TEntry")
        var.trace_add("write", changed)
        if p.type != "bool" and not valid(p.type, p.value):
            widget.configure(style="Invalid.TEntry")
        return widget

    def _columns(self, parent, params):
        if not params:
            ttk.Label(parent, text="No other parameters.", foreground="gray40").pack(anchor="w", pady=4)
            return
        columns = ttk.Frame(parent)
        columns.pack(fill=tk.BOTH, expand=True)
        columns.columnconfigure(0, weight=1, uniform="col")
        columns.columnconfigure(1, weight=1, uniform="col")
        columns.rowconfigure(0, weight=1)
        half = (len(params) + 1) // 2
        for c, column in enumerate((params[:half], params[half:])):
            frame = ScrollFrame(columns, height=140)     # short: the window fits the screen; it grows with it
            frame.grid(row=0, column=c, sticky="nsew", padx=(0, 6) if c == 0 else (6, 0))
            frame.inner.columnconfigure(1, weight=1)
            for r, p in enumerate(column):
                self._param_row(frame.inner, r, p)

    # -------------------------------------------------------------------------------------------------- general
    def _make_general(self):
        task = self.task
        head = ttk.Frame(self.general)
        head.pack(fill=tk.X, pady=(0, 6))
        ttk.Label(head, text="Task name:").pack(side=tk.LEFT)
        self.name_var = tk.StringVar(self, value=task.name)
        entry = ttk.Entry(head, textvariable=self.name_var, width=24)
        entry.pack(side=tk.LEFT, padx=(4, 12))
        entry.bind("<Return>", lambda e: self._rename(entry))
        entry.bind("<FocusOut>", lambda e: self._rename(entry))
        ttk.Label(head, text="Report level:").pack(side=tk.LEFT)
        severity = tk.StringVar(self, value=task.severity)
        box = ttk.Combobox(head, textvariable=severity, values=self.helpers["severities"], width=9, state="readonly")
        box.pack(side=tk.LEFT, padx=(4, 12))
        box.bind("<<ComboboxSelected>>", lambda e: self._set_severity(severity.get()))
        ttk.Label(head, text="Class: " + task.cls + ("" if task.known else "   (not in the current build)"),
                  foreground="gray35" if task.known else "firebrick").pack(side=tk.LEFT)
        ToolTip(ttk.Button(head, text="Defaults", command=self.reset),
                "Set the parameters of the task to their default values (the filters and objects chosen are kept)"
                ).widget.pack(side=tk.RIGHT)
        params = general_parameters(task, self.templates)
        ttk.Label(head, text="%d parameters" % len(params), foreground="gray40").pack(side=tk.RIGHT, padx=8)
        if self.kinds:
            self.filters_box = ttk.LabelFrame(self.general, text="  Used by this task (created by FilterCreator, "
                                                                 "defined in the Filters pane)  ", padding=(8, 4))
            self.filters_box.pack(fill=tk.X, pady=(0, 8))
        self._columns(self.general, params)

    def _rename(self, entry):
        new = self.name_var.get().strip()
        if new == self.task.name:
            entry.configure(style="TEntry")
            return
        error = self.rename_task(self.task, new)
        if error:
            entry.configure(style="Invalid.TEntry")
            self.problems.set(error)
            return
        entry.configure(style="TEntry")
        self.refresh()

    def _set_severity(self, value):
        if self.task.severity != value:
            self.task.severity = value
            self._changed()

    def reset(self):
        """Set the parameters of the task to their default values (its choices are kept)."""
        for p in self.task.params:
            if hasattr(p, "widget_var"):
                p.widget_var.set(p.default)
            else:
                p.value = p.default
        self._changed()

    # -------------------------------------------------------------------------------------------------- filters
    def _make_filters(self):
        """One line per kind the task supports: how many it uses, then a menu of names for each."""
        box = self.filters_box
        for child in box.winfo_children():
            child.destroy()
        box.columnconfigure(2, weight=1)
        choices = F.choices(self.task)
        r = -1
        for kind in self.kinds:
            r += 1
            if kind in F.MAPS_KINDS:
                self._make_maps_choice(box, r, kind)
                continue
            names = self.library.names(kind)
            chosen = list(choices.get(kind, []))
            ttk.Label(box, text=F.KIND_LABELS[kind] + ":").grid(row=r, column=0, sticky="nw", padx=(0, 6), pady=3)
            limit = len(set(names) | set(chosen))
            count = tk.StringVar(self, value=str(len(chosen)))
            menu = ttk.Combobox(box, textvariable=count, values=[str(n) for n in range(max(limit, len(chosen)) + 1)],
                                width=3, state="readonly")
            menu.grid(row=r, column=1, sticky="nw", pady=2)
            menu.bind("<<ComboboxSelected>>", lambda e, k=kind, v=count: self._set_count(k, int(v.get())))
            line = ttk.Frame(box)
            line.grid(row=r, column=2, sticky="ew", padx=(10, 0))
            if not names and not chosen:
                ttk.Label(line, text="none defined", foreground="gray40").pack(side=tk.LEFT, pady=3)
                ToolTip(ttk.Button(line, text="Filters pane…", command=lambda k=kind: self.show_filters(F.library_kind(k))),
                        "Show the Filters pane, where the objects of this kind are defined").widget.pack(
                    side=tk.LEFT, padx=8)
            for k, name in enumerate(chosen):
                ttk.Label(line, text="%d" % (k + 1)).grid(row=k // 4, column=2 * (k % 4), sticky="e", padx=(8, 3))
                var = tk.StringVar(self, value=name)
                name_menu = ttk.Combobox(line, textvariable=var, values=names, width=16, state="readonly")
                name_menu.grid(row=k // 4, column=2 * (k % 4) + 1, sticky="w", pady=2)
                if name not in names:
                    name_menu.configure(style="Invalid.TCombobox")
                name_menu.bind("<<ComboboxSelected>>",
                               lambda e, kd=kind, i=k, v=var: self._set_choice(kd, i, v.get()))
            if kind in F.TASK_SETTING_KINDS:
                r += 1
                self._make_event_settings(box, r)

    _MODE_LABELS = {F.NO_MAPS: "None", F.ONE_FOR_ALL: "One for all particles",
                    F.PER_FILTERS: "Per event filter and particle filter"}

    def _make_maps_choice(self, box, row, kind):
        """Particle efficiencies or smearers (from the maps file of the Filters pane): none, one for all particles, or
        a grid of one per event filter (rows) and particle filter (columns)."""
        names = self.library.names(kind)
        chosen = list(F.choices(self.task).get(kind, []))
        ttk.Label(box, text=F.KIND_LABELS[kind] + ":").grid(row=row, column=0, sticky="nw", padx=(0, 6), pady=3)
        line = ttk.Frame(box)
        line.grid(row=row, column=1, columnspan=2, sticky="ew", pady=2)
        if not names and not chosen:
            ttk.Label(line, text="none: choose the maps file (Detector maps)", foreground="gray40").pack(side=tk.LEFT,
                                                                                                       pady=3)
            ToolTip(ttk.Button(line, text="Filters pane…", command=lambda k=kind: self.show_filters(k)),
                    "Show the Filters pane, where the maps file of the efficiencies and smearers is chosen"
                    ).widget.pack(side=tk.LEFT, padx=8)
            return
        mode = F.maps_mode(self.task, kind)
        labels = [self._MODE_LABELS[m] for m in (F.NO_MAPS, F.ONE_FOR_ALL, F.PER_FILTERS)]
        mode_var = tk.StringVar(self, value=self._MODE_LABELS[mode])
        menu = ttk.Combobox(line, textvariable=mode_var, values=labels, width=32, state="readonly")
        menu.pack(side=tk.LEFT, anchor="n")
        menu.bind("<<ComboboxSelected>>", lambda e, k=kind, v=mode_var: self._set_maps_mode(
            k, {label: m for m, label in self._MODE_LABELS.items()}[v.get()]))

        def cell(parent, index, name):
            var = tk.StringVar(self, value=name)
            combo = ttk.Combobox(parent, textvariable=var, values=names, width=16, state="readonly")
            if name not in names:
                combo.configure(style="Invalid.TCombobox")
            combo.bind("<<ComboboxSelected>>", lambda e, kd=kind, i=index, v=var: self._set_choice(kd, i, v.get()))
            return combo
        if mode == F.ONE_FOR_ALL:
            cell(line, 0, chosen[0]).pack(side=tk.LEFT, padx=(10, 0), anchor="n")
        elif mode == F.PER_FILTERS:
            events, particles = F.filter_grid(self.task)
            rows, columns = events or ["(all events)"], particles or ["(all particles)"]
            grid = ttk.Frame(line)
            grid.pack(side=tk.LEFT, padx=(10, 0))
            if len(chosen) != len(rows) * len(columns):
                ttk.Label(grid, text="%d chosen for %d pairs of filters: choose the mode again" % (
                    len(chosen), len(rows) * len(columns)), foreground="firebrick").grid(row=0, column=0)
                return
            for j, p in enumerate(columns):
                ttk.Label(grid, text=p, foreground="gray25").grid(row=0, column=j + 1, sticky="w", padx=2)
            for i, e in enumerate(rows):
                ttk.Label(grid, text=e, foreground="gray25").grid(row=i + 1, column=0, sticky="e", padx=(0, 6))
                for j in range(len(columns)):
                    k = i * len(columns) + j
                    cell(grid, k, chosen[k]).grid(row=i + 1, column=j + 1, sticky="w", padx=2, pady=1)

    def _set_maps_mode(self, kind, mode):
        F.set_maps_mode(self.task, kind, mode, self.library)
        self.refresh()
        self._changed()

    def _make_event_settings(self, box, row):
        """What the task does with its events: uses them (analyzer), creates them (generator, reader), imports
        or exports them (Datum files)."""
        line = ttk.Frame(box)
        line.grid(row=row, column=2, sticky="w", padx=(10, 0), pady=(0, 4))
        for name, label in (("USE", "Use (analyze)"), ("CREATE", "Create (generate, read)")):
            self._event_flag(line, name, label)
        ttk.Frame(line, width=8).pack(side=tk.LEFT)
        for action, word in (("IMPORT", "from"), ("EXPORT", "to")):
            self._event_flag(line, action, action.capitalize())
            for name, label, width in ((action + ":PATH", word, 8), (action + ":FILE_NAME", "file", 12)):
                p = self.task.param("EVENT:" + name)
                if p is None:
                    continue
                ttk.Label(line, text=label).pack(side=tk.LEFT, padx=(0, 2))
                var = tk.StringVar(self, value=p.value)
                ttk.Entry(line, textvariable=var, width=width).pack(side=tk.LEFT, padx=(0, 6))
                var.trace_add("write", lambda *a, q=p, v=var: self._set_event(q, v.get().strip()))

    def _event_flag(self, parent, name, label):
        p = self.task.param("EVENT:" + name)
        if p is None:
            return
        var = tk.BooleanVar(self, value=p.value == "true")
        ToolTip(ttk.Checkbutton(parent, text=label, variable=var,
                                command=lambda: self._set_event(p, "true" if var.get() else "false")),
                EVENT_FLAG_HINTS.get(name, "")).widget.pack(side=tk.LEFT, padx=(0, 6))

    def _set_event(self, p, value):
        if p.value != value:
            p.value = value
            self._changed()

    def _set_count(self, kind, n):
        before = F.filter_grid(self.task)
        choices = F.choices(self.task)
        chosen = list(choices.get(kind, []))
        names = self.library.names(kind)
        del chosen[n:]
        for name in names:
            if len(chosen) >= n:
                break
            if name not in chosen:
                chosen.append(name)
        if chosen:
            choices[kind] = chosen
        else:
            choices.pop(kind, None)
        F.regrid_maps(self.task, before)
        self.refresh()
        self._changed()

    def _set_choice(self, kind, index, name):
        before = F.filter_grid(self.task)
        chosen = F.choices(self.task)[kind]
        if chosen[index] != name:
            chosen[index] = name
            F.regrid_maps(self.task, before)
            self.refresh()
            self._changed()

    # -------------------------------------------------------------------------------------------------- histograms
    def _make_histograms(self):
        tab = self.histograms_tab
        selected = getattr(self, "_selected_folder", None)
        for child in tab.winfo_children():
            child.destroy()
        options = F.histogram_options(self.task)
        self._make_lists(tab)
        all_folders = [f for f in F.folders(self.task, self.templates) if F.list_used(self.task, f.list)]
        base = [f for f in all_folders if not f.derived]
        head = ttk.Frame(tab)
        head.pack(fill=tk.X, pady=(0, 6))
        same = tk.BooleanVar(self, value=options.same_binning)
        ToolTip(ttk.Checkbutton(head, text="Same binning for all folders", variable=same,
                                command=lambda: self._set_same(same.get())),
                "One binning for all the folders of the task; uncheck it to bin some folders differently"
                ).widget.pack(side=tk.LEFT)
        ttk.Label(head, text="%d folders (%d of histograms, %d of derived histograms)"
                  % (len(all_folders), len(base), len(all_folders) - len(base)),
                  foreground="gray40").pack(side=tk.RIGHT)
        body = ttk.Frame(tab)
        body.pack(fill=tk.BOTH, expand=True)
        left = ttk.Frame(body)
        left.pack(side=tk.LEFT, fill=tk.Y)
        ttk.Label(left, text="Binning of:", style="Section.TLabel").pack(anchor="w")
        box = ttk.Frame(left)
        box.pack(fill=tk.BOTH, expand=True)
        self.folder_list = tk.Listbox(box, width=34, exportselection=False, activestyle="none")
        bar = ttk.Scrollbar(box, orient=tk.VERTICAL, command=self.folder_list.yview)
        self.folder_list.configure(yscrollcommand=bar.set)
        self.folder_list.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        bar.pack(side=tk.RIGHT, fill=tk.Y)
        self._list_entries = [None]
        self.folder_list.insert(tk.END, DEFAULT_ENTRY)
        if not options.same_binning:
            for f in base:
                mark = " •" if options.binning.get(f.combination) else ""
                self.folder_list.insert(tk.END, f.folder + mark)
                self._list_entries.append(f.combination)
        ttk.Label(left, text="Derived folders (%s) use the\nbinning of their folder; •: own binning."
                  % F.DERIVED_SUFFIX, foreground="gray40", justify=tk.LEFT).pack(anchor="w", pady=(4, 0))
        if not base:
            ttk.Label(left, text="No folder: choose event and\nparticle filters (Filters tab).",
                      foreground="firebrick", justify=tk.LEFT).pack(anchor="w", pady=(4, 0))
        self.binning_area = ttk.Frame(body)
        self.binning_area.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=(12, 0))
        index = self._list_entries.index(selected) if selected in self._list_entries else 0
        self.folder_list.selection_set(index)
        self.folder_list.bind("<<ListboxSelect>>", lambda e: self._show_binning())
        self._show_binning()

    def _make_lists(self, tab):
        """Use, creation and import of each list of folders; a used list has one folder per combination of the filters
        chosen, in the folder of the task in the output file of the job."""
        run = ttk.Frame(tab)
        run.pack(fill=tk.X, pady=(0, 6))
        ttk.Label(run, text="Run:", style="Section.TLabel").pack(side=tk.LEFT, padx=(0, 8))
        mode = F.histogram_mode(self.task, self.templates)
        var = tk.StringVar(self, value=mode)
        for value, text in ((F.FILL, "Fill the histograms (event loop, in an EventIterator)"),
                            (F.DERIVED, "Compute the derived histograms from those of a fill run (in a FileIterator)")):
            hint = {F.FILL: "The task runs in the event loop and fills its histograms event by event",
                    F.DERIVED: "The task computes the derived histograms from the output file of a fill run, "
                               "without event loop"}[value]
            ToolTip(ttk.Radiobutton(run, text=text, value=value, variable=var,
                                    command=lambda v=var: self._set_mode(v.get())),
                    hint).widget.pack(side=tk.LEFT, padx=(0, 14))
        if mode == F.CUSTOM:
            ttk.Label(run, text="(set by hand below)", foreground="gray40").pack(side=tk.LEFT)
        box = ttk.LabelFrame(tab, text="  Histograms, in the output file of the job: a folder %s/<event filter>_<particle "
                                       "filter> per combination, for each list used  " % self.task.name, padding=(8, 4))
        box.pack(fill=tk.X, pady=(0, 8))
        all_folders = F.folders(self.task, self.templates)
        for r, l in enumerate(F.folder_lists(self.task, self.templates)):
            n = len([f for f in all_folders if f.list == l])
            used = F.list_used(self.task, l)
            ttk.Label(box, text="%s (%s)" % (F.list_label(self.task, self.templates, l), F.list_key(l)),
                      style="Overridden.TLabel" if used else "TLabel").grid(row=r, column=0, sticky="w", pady=2)
            line = ttk.Frame(box)
            line.grid(row=r, column=1, sticky="w", padx=(8, 0), pady=2)
            self._list_flag(line, l, "USE", "Use")
            nE = len(F.choices(self.task).get("EVENT_FILTER", []))
            nP = len(F.choices(self.task).get("PARTICLE_FILTER", []))
            if self.layout == "folders":
                rank = F.folder_rank(self.task, self.templates)
                product = " \u00d7 ".join(["%d" % nE] + ["%d" % nP] * rank)
                if rank == 2 and used:
                    product = "%d \u00d7 %d single + %s pair" % (nE, nP, product)
                    n = nE * nP + n
            else:
                product = "%d \u00d7 %d%s" % (nE, nP, " \u00d7 %d" % nP if n == nE * nP * nP and nP > 1 else "")
            ttk.Label(line, text=("%s = %d folders" % (product, n)) if used else "no folder",
                      foreground="gray40").pack(side=tk.LEFT, padx=(4, 16))
            self._list_flag(line, l, "CREATE", "Create (filled by this run)", used)
            self._list_flag(line, l, "IMPORT", "Import (from the input file of the job)", used)

    def _set_mode(self, mode):
        F.set_histogram_mode(self.task, self.templates, mode)
        self._make_histograms()
        self._changed()

    def _list_flag(self, parent, list_index, name, label, enabled=True):
        p = self.task.param("%s:%s" % (F.list_key(list_index), name))
        if p is None:
            return
        var = tk.BooleanVar(self, value=p.value == "true")
        ToolTip(ttk.Checkbutton(parent, text=label, variable=var, state=tk.NORMAL if enabled else tk.DISABLED,
                                command=lambda: self._set_list(p, "true" if var.get() else "false", name == "USE")),
                LIST_FLAG_HINTS.get(name, "")).widget.pack(side=tk.LEFT, padx=(0, 6))

    def _set_list(self, p, value, remake):
        if p.value != value:
            p.value = value
            if remake:                      # used or not: its folders appear or go
                self._make_histograms()
            self._changed()

    def _set_same(self, same):
        F.histogram_options(self.task).same_binning = same
        self._make_histograms()
        self._changed()

    def _show_binning(self):
        for child in self.binning_area.winfo_children():
            child.destroy()
        selection = self.folder_list.curselection()
        combination = self._list_entries[selection[0]] if selection else None
        self._selected_folder = combination
        scroll = ScrollFrame(self.binning_area)
        scroll.pack(fill=tk.BOTH, expand=True)
        inner = scroll.inner
        inner.columnconfigure(2, weight=1)          # the notes of the defaults next to the fields
        keys = F.binning_keys(self.task, self.templates)
        if combination is None:
            ttk.Label(inner, text="Binning of all the folders (HISTOGRAM group of the task)",
                      style="Section.TLabel").grid(row=0, column=0, columnspan=3, sticky="w", pady=(0, 4))
            for r, key in enumerate(keys):
                p = self.task.param("HISTOGRAM:" + key)
                if p is not None:
                    self._param_row(inner, r + 1, p, label="%s  (%s)" % (key, p.type))
            return
        options = F.histogram_options(self.task)
        head = ttk.Frame(inner)
        head.grid(row=0, column=0, columnspan=3, sticky="ew", pady=(0, 4))
        ttk.Label(head, text="Binning of the folders of " + " × ".join(combination),
                  style="Section.TLabel").pack(side=tk.LEFT)
        ToolTip(ttk.Button(head, text="Use the defaults", command=lambda: self._clear_folder(combination)),
                "Remove the binning set for this folder: it uses the binning of all the folders again"
                ).widget.pack(side=tk.RIGHT)
        overrides = options.binning.get(combination, {})
        valid, partial = self.helpers["valid_value"], self.helpers["partial_value"]
        for r, key in enumerate(keys):
            p = self.task.param("HISTOGRAM:" + key)
            if p is None:
                continue
            own = key in overrides
            label = ttk.Label(inner, text="%s  (%s)" % (key, p.type), style="Overridden.TLabel" if own else "TLabel")
            label.grid(row=r + 1, column=0, sticky="w", padx=(0, 8), pady=1)
            var = tk.StringVar(self, value=overrides.get(key, p.value))
            if p.type == "bool":
                widget = ttk.Combobox(inner, textvariable=var, values=("true", "false"), state="readonly", width=8)
            else:
                widget = ttk.Entry(inner, textvariable=var, width=18)
                if p.type in ("int", "long", "double"):
                    check = (inner.register(lambda text, t=p.type: partial(t, text)), "%P")
                    widget.configure(validate="key", validatecommand=check)
            widget.grid(row=r + 1, column=1, sticky="w", pady=1)
            note = ttk.Label(inner, text="" if not own else "default: " + p.value, foreground="gray40")
            note.grid(row=r + 1, column=2, sticky="w", padx=8)

            def changed(*_args, k=key, v=var, w=widget, lab=label, n=note, default=p.value, t=p.type):
                value = v.get()
                if t != "bool":
                    w.configure(style="TEntry" if valid(t, value) else "Invalid.TEntry")
                    if not valid(t, value):
                        return
                folder = options.binning.setdefault(combination, {})
                if value == default:
                    folder.pop(k, None)
                else:
                    folder[k] = value
                if not folder:
                    options.binning.pop(combination, None)
                own_ = k in folder
                lab.configure(style="Overridden.TLabel" if own_ else "TLabel")
                n.configure(text="default: " + default if own_ else "")
                self._mark_folder(combination)
                self._changed()
            var.trace_add("write", changed)

    def _mark_folder(self, combination):
        if combination not in self._list_entries:
            return
        i = self._list_entries.index(combination)
        text = self.folder_list.get(i).rstrip(" •")
        if F.histogram_options(self.task).binning.get(combination):
            text += " •"
        self.folder_list.delete(i)
        self.folder_list.insert(i, text)
        self.folder_list.selection_set(i)

    def _clear_folder(self, combination):
        F.histogram_options(self.task).binning.pop(combination, None)
        self._mark_folder(combination)
        self._show_binning()
        self._changed()
