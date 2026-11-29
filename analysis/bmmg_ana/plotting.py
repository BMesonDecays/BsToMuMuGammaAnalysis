"""Plots with matplotlib + mplhep (CMS style) and hist."""
import os

import matplotlib

matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
import mplhep as hep  # noqa: E402
import numpy as np  # noqa: E402
from hist import Hist  # noqa: E402

hep.style.use('CMS')


def _label(ax, data=False, lumi=None, label='Work in progress'):
    """CMS label; data=False adds 'Simulation'."""
    kw = dict(ax=ax, data=data, label=label, loc=0, com=13.6)
    if lumi:
        kw['lumi'] = '%.3g' % lumi
    try:
        hep.cms.label(**kw)
    except TypeError:   # other mplhep signatures
        hep.cms.text(label if data else 'Simulation ' + label, ax=ax)


def save(fig, path):
    os.makedirs(os.path.dirname(os.path.abspath(path)) or '.', exist_ok=True)
    fig.savefig(path, bbox_inches='tight')
    if path.endswith('.png'):
        fig.savefig(path[:-4] + '.pdf', bbox_inches='tight')
    plt.close(fig)


def histogram(values, bins, rng, weights=None):
    h = Hist.new.Reg(bins, *rng, flow=False).Weight()
    v = np.asarray(values, dtype=float)
    ok = np.isfinite(v)
    h.fill(v[ok], weight=None if weights is None else np.asarray(weights, dtype=float)[ok])
    return h


def shapes(samples, var, bins, rng, path, xlabel=None, logy=False, data=True):
    """Normalised shape comparison. samples: {label: (values, weights or None)}."""
    fig, ax = plt.subplots()
    for label, (values, weights) in samples.items():
        h = histogram(values, bins, rng, weights)
        total = h.sum().value
        if total > 0:
            hep.histplot(h / total, ax=ax, label=label, histtype='step', linewidth=2)
    ax.set_xlabel(xlabel or var)
    ax.set_ylabel('fraction of candidates / bin')
    if logy:
        ax.set_yscale('log')
    ax.legend()
    _label(ax, data=data)
    save(fig, path)


def data_vs_mc(data_values, mc, var, bins, rng, path, xlabel=None, blind=None, lumi=None, logy=False):
    """Data points over stacked MC with a data/MC ratio panel.

    mc: {label: (values, weights)}; blind: (lo, hi) window not shown for data.
    """
    if mc:
        fig, (ax, rax) = plt.subplots(2, 1, sharex=True, gridspec_kw=dict(height_ratios=[3, 1], hspace=0.05))
    else:
        fig, ax = plt.subplots()
    d = np.asarray(data_values, dtype=float)
    if blind:
        d = d[(d < blind[0]) | (d >= blind[1])]
    hd = histogram(d, bins, rng)
    # bin centres from the range: Axis.centers/edges are wrong with boost-histogram 1.3.2 in LCG_108
    edges = np.linspace(rng[0], rng[1], bins + 1)
    centers = 0.5 * (edges[1:] + edges[:-1])
    hidden = ((centers >= blind[0]) & (centers < blind[1])) if blind else np.zeros(len(centers), bool)
    hmc = [histogram(v, bins, rng, w) for v, w in mc.values()]
    if hmc:
        hep.histplot(hmc, ax=ax, stack=True, histtype='fill', label=list(mc.keys()))
    ax.errorbar(centers[~hidden], hd.values()[~hidden], yerr=np.sqrt(hd.variances()[~hidden]),
                fmt='o', color='black', markersize=4, label='data')
    if blind:
        ax.axvspan(*blind, color='grey', alpha=0.3, label='blinded')
    ax.set_xlim(*rng)
    ax.set_ylim(bottom=0)
    ax.set_ylabel('candidates / bin')
    if logy:
        ax.set_yscale('log')
    ax.legend()
    _label(ax, data=True, lumi=lumi)
    if not hmc:
        ax.set_xlabel(xlabel or var)
        save(fig, path)
        return
    ax.set_xlabel('')
    tot = sum(h.values() for h in hmc)
    with np.errstate(divide='ignore', invalid='ignore'):
        ratio = np.where(hidden, np.nan, hd.values() / tot)
        err = np.sqrt(hd.variances()) / tot
    rax.errorbar(centers, ratio, yerr=err, fmt='o', color='black', markersize=3)
    rax.axhline(1, color='grey', linestyle='--')
    rax.set_ylim(0, 2)
    rax.set_ylabel('data / MC')
    rax.set_xlabel(xlabel or var)
    save(fig, path)


def roc(labels, scores, path, weights=None):
    from sklearn.metrics import roc_auc_score, roc_curve
    fpr, tpr, _ = roc_curve(labels, scores, sample_weight=weights)
    auc = roc_auc_score(labels, scores, sample_weight=weights)
    fig, ax = plt.subplots()
    ax.plot(tpr, 1 - fpr, label='AUC = %.4f' % auc)
    ax.set_xlabel('signal efficiency')
    ax.set_ylabel('background rejection')
    ax.legend(loc='lower left')
    save(fig, path)
    return auc


def overtraining(train, test, path, bins=40, xlabel='BDT score'):
    """train/test: {'signal': scores, 'background': scores}; train as histograms, test as points."""
    fig, ax = plt.subplots()
    for (cls, color) in (('signal', 'tab:blue'), ('background', 'tab:red')):
        h = histogram(train[cls], bins, (0, 1))
        hep.histplot(h / max(h.sum().value, 1e-12), ax=ax, histtype='fill', alpha=0.3, color=color, label=cls + ' (train)')
        h = histogram(test[cls], bins, (0, 1))
        hep.histplot(h / max(h.sum().value, 1e-12), ax=ax, histtype='errorbar', color=color, label=cls + ' (test)')
    ax.set_xlabel(xlabel)
    ax.set_ylabel('fraction / bin')
    ax.set_yscale('log')
    ax.legend()
    save(fig, path)


def importance(series, path, xlabel='mean gain'):
    fig, ax = plt.subplots(figsize=(8, 0.4 * len(series) + 2))
    s = series[::-1]
    ax.barh(range(len(s)), s.values)
    ax.set_yticks(range(len(s)))
    ax.set_yticklabels(s.index, fontsize=14)
    ax.set_xlabel(xlabel)
    save(fig, path)


def history(histories, path):
    """Training curves. histories: per fold {'loss': [...], 'val_loss': [...]} (val_loss may be empty)."""
    fig, ax = plt.subplots()
    for i, h in enumerate(histories):
        color = 'C%d' % i
        ax.plot(np.arange(1, len(h['loss']) + 1), h['loss'], color=color, label='fold %d train' % i)
        if len(h.get('val_loss', [])):
            ax.plot(np.arange(1, len(h['val_loss']) + 1), h['val_loss'], color=color, ls='--', label='fold %d validation' % i)
    ax.set_xlabel('epoch')
    ax.set_ylabel('weighted loss')
    ax.legend(fontsize=12, ncol=2)
    save(fig, path)


def scan(scan_df, foms, path, best_threshold=None, xlabel='BDT score threshold'):
    fig, axes = plt.subplots(len(foms) + 1, 1, sharex=True, figsize=(9, 3 * (len(foms) + 1)))
    axes[0].plot(scan_df['threshold'], scan_df['S'], label='S')
    axes[0].plot(scan_df['threshold'], scan_df['B'], label='B')
    axes[0].set_yscale('log')
    axes[0].legend()
    for ax, fom in zip(axes[1:], foms):
        ax.plot(scan_df['threshold'], scan_df[fom])
        ax.set_ylabel(fom)
    for ax in axes:
        if best_threshold is not None:
            ax.axvline(best_threshold, color='grey', linestyle='--')
    axes[-1].set_xlabel(xlabel)
    save(fig, path)


def _weighted_corr(x, y, w):
    """Pearson correlation of x and y with weights w (None: unweighted)."""
    w = np.ones_like(x) if w is None else w
    sw = w.sum()
    if sw <= 0 or len(x) < 3:
        return np.nan
    mx, my = np.sum(w * x) / sw, np.sum(w * y) / sw
    cxy = np.sum(w * (x - mx) * (y - my)) / sw
    cxx, cyy = np.sum(w * (x - mx) ** 2) / sw, np.sum(w * (y - my) ** 2) / sw
    return cxy / np.sqrt(cxx * cyy) if cxx > 0 and cyy > 0 else np.nan


def plot_correlations(samples, variables, path, ranges=None, bins=40, labels=None, title=None, panel_size=2.4,
                      fontsize=7, quantiles=(0.005, 0.995)):
    """Correlation plots of every pair of variables on a grid (like seaborn's pairplot), as one PDF.

    samples: {label: (DataFrame, weights or None)}, one or two samples (e.g. signal MC and data sidebands).
    variables: list of column names (the grid is len(variables) x len(variables)).
    ranges: {variable: (lo, hi)}; variables without a range use the quantiles of all samples together.
    Discrete variables (integer values, at most 10 distinct ones, e.g. flags) get one bin per value.
    Layout:
      diagonal        normalised 1D distributions of all samples;
      below diagonal  2D distribution of the first sample (x: column variable, y: row variable);
      above diagonal  2D distribution of the second sample (if given), with the same axes as the mirrored panel
                      below the diagonal, so that the two samples can be compared across the diagonal;
    with the (weighted) Pearson correlation coefficient in each 2D panel. The 2D histograms are normalised per
    panel and drawn with a logarithmic colour scale as small embedded images (one pixel per bin, no smoothing:
    a small file, sharp at any zoom, and no full-page bitmap in memory); every panel has its own axis labels and
    tick labels, so each one is readable on its own when the PDF is zoomed.
    """
    from matplotlib.colors import LogNorm

    names = list(samples)
    if not 1 <= len(names) <= 2:
        raise ValueError('plot_correlations: one or two samples, got %d' % len(names))
    labels = labels or {}
    n = len(variables)
    # value arrays (finite in each variable separately; pairs use the rows finite in both)
    data = {}
    for s in names:
        df, w = samples[s]
        data[s] = ({v: np.asarray(df[v], dtype=float) for v in variables},
                   None if w is None else np.asarray(w, dtype=float))
    rng, discrete = {}, {}
    for v in variables:
        allv = np.concatenate([data[s][0][v] for s in names])
        allv = allv[np.isfinite(allv)]
        uniq = np.unique(allv[:200000])
        if 0 < len(uniq) <= 10 and np.all(uniq == np.round(uniq)) and len(np.unique(allv)) <= 10:
            uniq = np.unique(allv)
            discrete[v] = uniq
            rng[v] = (float(uniq.min()) - 0.5, float(uniq.max()) + 0.5)
            continue
        if ranges and v in ranges:
            rng[v] = tuple(ranges[v])
            continue
        lo, hi = (np.quantile(allv, quantiles) if len(allv) else (0., 1.))
        if hi <= lo:
            lo, hi = lo - 0.5, hi + 0.5
        rng[v] = (float(lo), float(hi))
    edges = {v: (np.arange(rng[v][0], rng[v][1] + 0.5) if v in discrete else np.linspace(rng[v][0], rng[v][1], bins + 1))
             for v in variables}

    def _cmap(name):
        # the light end of the map starts at a visible shade; empty bins are white (opaque: no anti-aliased edges
        # between filled and transparent pixels in PDF viewers)
        from matplotlib.colors import ListedColormap
        base = plt.get_cmap(name)
        cm = ListedColormap(base(np.linspace(0.15, 1.0, 256)))
        cm.set_bad('white')
        return cm

    colors = ['tab:blue', 'tab:red']
    cmaps = ['Blues', 'Reds']
    rc = {'font.size': fontsize, 'axes.labelsize': fontsize, 'axes.titlesize': fontsize,
          'xtick.labelsize': fontsize - 1, 'ytick.labelsize': fontsize - 1, 'legend.fontsize': fontsize - 1,
          'xtick.major.size': 2, 'ytick.major.size': 2, 'xtick.minor.size': 1, 'ytick.minor.size': 1,
          'xtick.major.pad': 1.5, 'ytick.major.pad': 1.5, 'axes.linewidth': 0.6, 'axes.labelpad': 1.5,
          'xtick.top': False, 'ytick.right': False, 'xtick.minor.visible': False, 'ytick.minor.visible': False}
    with plt.rc_context(rc):
        size = panel_size * n
        fig, axes = plt.subplots(n, n, figsize=(size, size), squeeze=False, dpi=72)
        # fixed spacing (tight_layout needs a full-size renderer): room for each panel's tick and axis labels
        margin = 0.55 / size
        fig.subplots_adjust(left=margin, right=1 - 0.15 / size, bottom=margin, top=1 - (0.5 if title else 0.15) / size,
                            wspace=0.42, hspace=0.42)
        for i, vy in enumerate(variables):          # row: y variable
            for j, vx in enumerate(variables):      # column: x variable
                ax = axes[i, j]
                if i == j:
                    for k, s in enumerate(names):
                        x = data[s][0][vx]
                        w = data[s][1]
                        ok = np.isfinite(x)
                        h, _ = np.histogram(x[ok], bins=edges[vx], weights=None if w is None else w[ok])
                        if h.sum() > 0:
                            ax.stairs(h / h.sum(), edges[vx], color=colors[k], lw=0.9, label=s)
                    ax.set_ylabel('fraction / bin')
                    if i == 0:
                        ax.legend(loc='best', frameon=False)
                else:
                    k = 0 if i > j else 1           # below the diagonal: first sample; above: second
                    if k >= len(names):
                        ax.axis('off')
                        continue
                    s = names[k]
                    # above the diagonal the axes are swapped so that each panel mirrors the one below
                    px, py = (vx, vy) if k == 0 else (vy, vx)
                    x, y = data[s][0][px], data[s][0][py]
                    w = data[s][1]
                    ok = np.isfinite(x) & np.isfinite(y)
                    ww = None if w is None else w[ok]
                    h, _, _ = np.histogram2d(x[ok], y[ok], bins=[edges[px], edges[py]], weights=ww)
                    tot = h.sum()
                    if tot > 0:
                        h = h / tot
                        pos = h[h > 0]
                        ax.imshow(np.where(h > 0, h, np.nan).T, origin='lower', aspect='auto', cmap=_cmap(cmaps[k]),
                                  extent=(rng[px][0], rng[px][1], rng[py][0], rng[py][1]), interpolation='nearest',
                                  norm=LogNorm(vmin=pos.min(), vmax=pos.max()))
                    rho = _weighted_corr(x[ok], y[ok], ww)
                    ax.text(0.03, 0.97, '%s\nρ = %.2f' % (s, rho), transform=ax.transAxes, va='top', ha='left',
                            fontsize=fontsize - 1, color=colors[k],
                            bbox=dict(boxstyle='round,pad=0.15', fc='white', ec='none', alpha=0.7))
                    ax.set_xlim(*rng[px])
                    ax.set_ylim(*rng[py])
                    ax.set_ylabel(labels.get(py, py))
                    vx = px
                    ax.locator_params(axis='y', nbins=4)
                    if py in discrete:
                        ax.set_yticks(discrete[py])
                ax.set_xlabel(labels.get(vx, vx))
                ax.tick_params(axis='x', labelrotation=30)
                ax.locator_params(axis='x', nbins=4)
                if vx in discrete:
                    ax.set_xticks(discrete[vx])
        if title:
            fig.suptitle(title, fontsize=fontsize + 4, y=1 - 0.12 / size, va='top')
        os.makedirs(os.path.dirname(os.path.abspath(path)) or '.', exist_ok=True)
        fig.savefig(path)
        plt.close(fig)
