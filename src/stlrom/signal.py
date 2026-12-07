"""Plotting helpers for Signals and robustness maps (need matplotlib)."""
from __future__ import annotations

from typing import TYPE_CHECKING, Any, Dict, Optional

if TYPE_CHECKING:
    import matplotlib.axes
    from ._stlrom import Signal

__all__ = ["plot", "plot_rob_map", "plot_rob_map_widget", "RobustnessMap"]

#: {depth: {subformula: {"z": Signal, "z_low": Signal, "z_up": Signal}}}
RobustnessMap = Dict[int, Dict[str, Dict[str, "Signal"]]]


def samples_to_points(samples, end_time, with_samples=False):
    import numpy as np
    times = []
    values = []
    samples_times = []
    samples_values = []

    for i in range(len(samples) - 1):
        s = samples[i]
        sn = samples[i + 1]
        
        sn_v = s.value_at(sn.time)
        times += [s.time, sn.time]
        values += [s.value, sn_v]
        
        if with_samples:
            samples_times += [s.time, sn.time, np.nan]
            samples_values += [s.value, sn_v, np.nan]

    # Last segment (to end_time)
    sn = samples[-1]

    sn_v = sn.value_at(end_time)
    times += [sn.time, end_time]
    values += [sn.value, sn_v]

    if with_samples:
        samples_times += [sn.time, end_time, np.nan]
        samples_values += [sn.value, sn_v, np.nan]
    
    return times, values, samples_times, samples_values


def plot(self: Signal, label: Optional[str] = None, ax: Optional[matplotlib.axes.Axes] = None,
         title: str = 'Signal Plot', **kwargs: Any) -> matplotlib.axes.Axes:
    """Plot the signal (available as ``Signal.plot``).

    Args:
        label: legend label; defaults to "Signal <n>".
        ax: axes to draw on; a new figure is created if None.
        title: axes title.
        **kwargs: ``draw_samples`` (bool, mark the samples, default False),
            ``plot_sat`` (bool, also plot the Boolean satisfaction on a second axis, default False),
            ``legend`` (bool, default True), ``draw_canvas`` (bool, default True),
            ``plot_rob`` (bool, draw the signal itself, default True);
            anything else is passed to ``matplotlib.axes.Axes.plot``.

    Returns:
        The axes drawn on.
    """
    import matplotlib.pyplot as plt

    draw_canvas = kwargs.pop('draw_canvas', True)
    draw_samples = kwargs.pop('draw_samples', False)
    draw_tube = kwargs.pop('draw_tube', False)
    plot_sat = kwargs.pop('plot_sat', False)
    plot_rob = kwargs.pop('plot_rob', True)
    legend = kwargs.pop('legend', True)
    title = kwargs.pop('title', None)

    samples_list = self.get_samples_list()

    if ax is None:
        ax = plt.figure(figsize=(15, 5)).gca()

    if label is None:
        label = f'Signal {len(ax.get_lines()) + 1}'

    ax.set_xlabel('Time')
    ax.set_ylabel('Value')
    if title is not None:
        ax.set_title(title)
    ax.grid(True)
        
    if len(samples_list) == 0:
        print(f"{label}: No samples to plot.")
        return ax

    times, values, samples_times, samples_values = samples_to_points(samples_list, self.end_time, draw_samples)

    if plot_rob:    
        if draw_samples:
            l_line, = ax.plot(samples_times, samples_values, **kwargs)    
            c = l_line.get_color()
            ax.plot(times, values, linestyle='--', color=c)    
            
            ax.plot(
                [s.time for s in samples_list],
                [s.value for s in samples_list],
                linestyle='None',
                marker='o',
                color=c
            )
        else:
            l_line, = ax.plot(times, values, **kwargs)    
            
        l_line.set_label(label)
    
    if plot_rob:
        if draw_samples:
            l_line, = ax.plot(samples_times, samples_values, **kwargs)    
            c = l_line.get_color()
            ax.plot(times, values, linestyle='--', color=c)    

            ax.plot(
                [s.time for s in samples_list],
                [s.value for s in samples_list],
                linestyle='None',
                marker='o',
                color=c
            )
        else:
            l_line, = ax.plot(times, values, **kwargs)    
        
        l_line.set_label(label)

    if draw_tube:
        lower_list = self.get_lower_list()
        upper_list = self.get_upper_list()
        if len(lower_list) == 0 or len(upper_list) == 0:
            print(f"{label}: No tube to plot.")
            return ax

        l_times, l_values, _, _ = samples_to_points(lower_list, self.end_time)
        u_times, u_values, _, _ = samples_to_points(upper_list, self.end_time)

        c = l_line.get_color()
        ax.fill(l_times + u_times[::-1], l_values + u_values[::-1], facecolor=c, edgecolor=None, alpha=.3, **kwargs)

    if draw_canvas:
        ax.figure.canvas.draw()

    h, l = ax.get_legend_handles_labels()

    if plot_sat:
        y_sat = self.copy()
        y_sat.compute_boolean(self)
        ax_bool = ax.twinx(); ax_bool.set_yticks([0, 1]); ax_bool.set_yticklabels(['FALSE', 'TRUE']);
        y_sat.plot(f"{label} (Boolean sat.)", ax=ax_bool, color='black', linestyle='--', legend=False)

        h2, l2 = ax_bool.get_legend_handles_labels()
        h.extend(h2)
        l.extend(l2)

    if legend:
        ax.legend(h, l)

    return ax


def plot_rob_map(rob_map: RobustnessMap, max_depth: Optional[int] = None, to_plot: str = "robustness",
                 ax: Optional[matplotlib.axes.Axes] = None, same_figure: bool = False, title: str = 'Robustness Map') -> matplotlib.axes.Axes:
    """Plot the subformula signals of a robustness map.

    Args:
        rob_map: result of ``get_robustness_map`` or ``get_online_robustness_map``.
        max_depth: only plot subformulas up to this depth (root is 0).
        to_plot: "robustness", "lower" or "upper".
        ax: axes for the root formula; a new figure is created if None.
        same_figure: draw every subformula on the same axes instead of one figure each.
        title: axes title.

    Returns:
        The last axes drawn on.

    Raises:
        ValueError: if ``to_plot`` is not one of the three names.
    """
    keys = sorted(rob_map)
    if max_depth is not None:
        max_depth = min(max_depth, keys[-1])
        keys = [k for k in keys if k <= max_depth]

    if to_plot not in {"robustness", "lower", "upper"}:
        raise ValueError(f"Invalid to_plot value: {to_plot}. Must be one of 'robustness', 'lower', or 'upper'.")
    
    first_formula = next(iter(rob_map[keys[0]]))
    signal = rob_map[keys[0]][first_formula]
    if to_plot == "robustness":
        signal = signal["z"]
    elif to_plot == "lower":
        title = "Lower Robustness Map" if title == 'Robustness Map' else title
        signal = signal["z_tube"].lower_signal
    elif to_plot == "upper":
        title = "Upper Robustness Map" if title == 'Robustness Map' else title
        signal = signal["z_tube"].upper_signal
    ax = signal.plot(label=f"{first_formula} [depth {keys[0]}]", ax=ax, title=title, draw_canvas=False)
    for key in keys[1:]:
        for formula, info in rob_map[key].items():
            if not same_figure:
                ax.figure.canvas.draw()
            if to_plot == "robustness":
                ax = info["z"].plot(label=f"{formula} [depth {key}]", ax=ax if same_figure else None, title=title, draw_canvas=False)
            elif to_plot == "lower":
                ax = info["z_tube"].lower_signal.plot(label=f"{formula} [depth {key}]", ax=ax if same_figure else None, title=title, draw_canvas=False)
            elif to_plot == "upper":
                ax = info["z_tube"].upper_signal.plot(label=f"{formula} [depth {key}]", ax=ax if same_figure else None, title=title, draw_canvas=False)
    ax.figure.canvas.draw()

    return ax



def plot_rob_map_widget(rob_map: RobustnessMap, title: str = 'Robustness Map') -> None:
    """Interactive robustness-map plot for Jupyter: choose depths and robustness/lower/upper.

    Needs ipywidgets (``pip install stlrom[dev]``).
    """
    import ipywidgets as widgets
    import matplotlib.pyplot as plt

    sorted_depths = sorted(rob_map.keys())

    depth_checkboxes = [widgets.Checkbox(value=(i==0), description=f"Depth {i}") for i in sorted_depths[:-1]]
    depth_checkboxes.append(widgets.Checkbox(value=False, description=f"Plot Data"))

    rob_dropdown = widgets.Dropdown(options=[('Robustness', 'z'), ('Lower', 'z_low'), ('Upper', 'z_up')], description='Robustness:')
    
    def plot_depth(robustness, **depths):
        any_plotted = False
        ax = plt.figure(figsize=(15, 5)).gca()
        selected = [int(depth) for depth, checked in depths.items() if checked]

        if sorted_depths[-1] in selected:
            for formula, info in rob_map[sorted_depths[-1]].items():
                if info["z"] is not None and len(info["z"].get_samples_list()) > 0:
                    info["z"].plot(label=f"{formula}", title=title, ax=ax)
                    any_plotted = True
            selected.remove(sorted_depths[-1])

        for depth in selected:
            for formula, info in rob_map[depth].items():
                if info[robustness] is not None and len(info[robustness].get_samples_list()) > 0:
                    info[robustness].plot(label=f"{formula}", title=title, ax=ax)
                    any_plotted = True
                else:
                    # print(f"No data to plot for formula '{formula}' at depth {depth}.")
                    pass
        if not any_plotted:
            ax.text(0.5, 0.5, 'No data to plot for selected depth(s) and robustness type.', horizontalalignment='center', verticalalignment='center', transform=ax.transAxes)

    widgets.interact(plot_depth, robustness=rob_dropdown, **{str(depth): checkbox for depth, checkbox in zip(sorted_depths, depth_checkboxes)})