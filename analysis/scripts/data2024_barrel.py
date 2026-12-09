#!/usr/bin/env python3
"""2024 ParkingDoubleMuonLowMass data (config/convert_data2024.yaml), mmg channel: candidates with a barrel
photon (pho_isEB == 1) and a resonant dimuon (dimu_resonance == 1).

    python3 scripts/data2024_barrel.py [--parquet ~/bmmg/parquet_data2024/Parking2024]
                                       [--output ~/bmmg/results/data2024/barrel] [--selection "..."]

--selection: an extra pandas query on top of the barrel/resonance selection.

Plots (PNG and PDF): B candidate mass m(mumugamma) and photon MVA phoMvaNoMu.
Writes hlt_counts.md: how often each HLT path fired (event flag trg_, and fired with both muons matched).
"""
import argparse
import glob
import os
import textwrap

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
import pandas as pd  # noqa: E402

PATHS = ['DoubleMu4_3_Jpsi', 'DoubleMu4_3_LowMass', 'DoubleMu4_Jpsi_NoVertexing', 'DoubleMu4_LowMass_Displaced',
         'DoubleMu4_Jpsi_Displaced', 'DoubleMu4_JpsiTrkTrk_Displaced', 'DoubleMu4_3_Photon4_BsToMMG',
         'DoubleMu4_3_Displaced_Photon4_BsToMMG', 'DoubleMu4_3_Bs']
TRG = ['trg_' + p for p in PATHS] + ['mu1_trg_' + p for p in PATHS] + ['mu2_trg_' + p for p in PATHS]
COLS = ['evt_run', 'evt_lumi', 'evt_event', 'mass', 'massErr', 'dimu_mass', 'dimu_resonance', 'pho_isEB',
        'phoMvaNoMu'] + TRG
# (column, x label, bins, log x, log y)
VARS = [('cosAlpha2D', 'cos$\\alpha_{2D}$', np.linspace(-1, 1, 101), False, True),
        ('cosAlpha3D', 'cos$\\alpha_{3D}$', np.linspace(-1, 1, 101), False, True),
        ('cosAlpha3DVtxOnly', 'cos$\\alpha_{3D}$ (vertex only)', np.linspace(-1, 1, 101), False, True),
        ('pointingAngle', 'pointing angle [rad]', np.logspace(-6, np.log10(np.pi), 81), True, False),
        ('maxTrackCompatibility', 'max track compatibility', np.linspace(0, 1, 51), False, False),
        ('dimu_vtxProb', 'dimuon vertex probability', np.linspace(0, 1, 51), False, False),
        ('dimu_cosAlphaBS', 'dimuon cos$\\alpha_{BS}$', np.linspace(-1, 1, 101), False, True)]
COLS += [v[0] for v in VARS] + ['dimu_lxyBS', 'dimu_lxyBSErr']  # the last two for --selection
COLOUR, TEXT, GRID = '#257de0', '#333333', '#e6e6e6'


def load(base, selection=None):
    files = sorted(glob.glob(os.path.join(base, 'mmg', 'part-*.parquet')))
    parts = []
    for f in files:
        df = pd.read_parquet(f, columns=COLS)
        df = df[(df.pho_isEB == 1) & (df.dimu_resonance == 1)]
        if selection:
            df = df.query(selection)
        parts.append(df)
    return pd.concat(parts, ignore_index=True), len(files)


def style(ax):
    for s in ('top', 'right'):
        ax.spines[s].set_visible(False)
    for s in ('left', 'bottom'):
        ax.spines[s].set_color('#999999')
    ax.tick_params(colors=TEXT, labelcolor=TEXT)
    ax.grid(axis='y', color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)


def hist(x, bins, xlabel, title, out, logy=False):
    fig, ax = plt.subplots(figsize=(7.5, 4.8))
    h, _ = np.histogram(x, bins=bins)
    ax.stairs(h, bins, color=COLOUR, linewidth=2, fill=False)
    under, over = int((x < bins[0]).sum()), int((x > bins[-1]).sum())
    ax.set_xlabel(xlabel, color=TEXT)
    ax.set_ylabel('candidates / %.3g' % (bins[1] - bins[0]), color=TEXT)
    ax.set_title(title, color=TEXT, loc='left', fontsize=9.5)
    ax.text(0.98, 0.95, '%d candidates\nunderflow %d, overflow %d' % (len(x), under, over), transform=ax.transAxes,
            ha='right', va='top', fontsize=8.5, color=TEXT)
    if logy:
        ax.set_yscale('log')
    style(ax)
    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(out + '.' + ext, dpi=150)
    plt.close(fig)


def vars_grid(df, title, out):
    """One panel per VARS entry; under/overflow counts are written in each panel."""
    ncol = 4
    nrow = (len(VARS) + ncol - 1) // ncol
    fig, axes = plt.subplots(nrow, ncol, figsize=(4.2 * ncol, 3.4 * nrow))
    axes = axes.ravel()
    for ax, (col, xlabel, bins, logx, logy) in zip(axes, VARS):
        x = df[col].values
        if 'cosAlpha' in col:
            x = np.clip(x, -1.0, 1.0)  # float32 rounding gives values like 1 + 1.2e-7
        h, _ = np.histogram(x, bins=bins)
        ax.stairs(h, bins, color=COLOUR, linewidth=1.8)
        under, over = int((x < bins[0]).sum()), int((x > bins[-1]).sum())
        ax.text(0.03, 0.95, 'underflow %d\noverflow %d' % (under, over), transform=ax.transAxes, ha='left', va='top',
                fontsize=7.5, color=TEXT)
        if logx:
            ax.set_xscale('log')
        if logy:
            ax.set_yscale('log')
        ax.set_xlabel(xlabel, color=TEXT)
        ax.set_ylabel('candidates', color=TEXT)
        style(ax)
    for ax in axes[len(VARS):]:
        ax.axis('off')
    fig.suptitle(title + '  (%s candidates)' % format(len(df), ','), color=TEXT, fontsize=10, x=0.01, ha='left')
    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(out + '.' + ext, dpi=150)
    plt.close(fig)


COMPARE_COLOURS = ['#257de0', '#f47230', '#2a9d58', '#8e5cd9']  # categorical palette slots 1-4


def mass_compare(df, queries, bins, title, out):
    """Mass for each extra query, overlaid (absolute counts, linear scale)."""
    fig, ax = plt.subplots(figsize=(7.5, 5.2))
    for q, col in zip(queries, COMPARE_COLOURS):
        x = df.query(q).mass.values
        h, _ = np.histogram(x, bins=bins)
        ax.stairs(h, bins, color=col, linewidth=2,
                  label='%s  (%s in range, %s total)' % (q, format(int(h.sum()), ','), format(len(x), ',')))
    ax.set_ylim(0, ax.get_ylim()[1] * 1.25)  # room for the legend above the curves
    ax.set_xlabel('m($\\mu\\mu\\gamma$) [GeV]', color=TEXT)
    ax.set_ylabel('candidates / %.3g GeV' % (bins[1] - bins[0]), color=TEXT)
    ax.set_title(title, color=TEXT, loc='left', fontsize=9.5)
    ax.legend(frameon=False, fontsize=8.5, labelcolor=TEXT, loc='upper left')
    style(ax)
    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(out + '.' + ext, dpi=150)
    plt.close(fig)


MVA_CUTS = [-1.0, 0.0, 0.5, 0.8, 0.9]
MVA_COLOURS = ['#9ec5f4', '#6aa6ec', '#257de0', '#1659a8', '#0b3470']  # light to dark: looser to tighter


def mass_vs_mva(df, bins, title, out):
    """Mass distributions for phoMvaNoMu >= cut, overlaid (absolute counts, log scale)."""
    fig, ax = plt.subplots(figsize=(7.5, 5.2))
    for cut, col in zip(MVA_CUTS, MVA_COLOURS):
        x = df.mass[df.phoMvaNoMu >= cut].values
        h, _ = np.histogram(x, bins=bins)
        n_in = int(h.sum())
        ax.stairs(h, bins, color=col, linewidth=2, label='phoMvaNoMu $\\geq$ %g  (%s in range)' % (cut, format(n_in, ',')))
    ax.set_yscale('log')
    lo, hi = ax.get_ylim()
    ax.set_ylim(lo, hi * 40)  # room for the legend above the curves
    ax.set_xlabel('m($\\mu\\mu\\gamma$) [GeV]', color=TEXT)
    ax.set_ylabel('candidates / %.3g GeV' % (bins[1] - bins[0]), color=TEXT)
    ax.set_title(title, color=TEXT, loc='left', fontsize=9.5)
    ax.legend(frameon=False, fontsize=8.5, labelcolor=TEXT, loc='upper right', ncol=2)
    style(ax)
    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(out + '.' + ext, dpi=150)
    plt.close(fig)


def pct(n, d):
    return 100.0 * n / d if d else 0.0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--parquet', default='~/bmmg/parquet_data2024/Parking2024')
    ap.add_argument('--output', default='~/bmmg/results/data2024/barrel')
    ap.add_argument('--selection', help='extra pandas query')
    ap.add_argument('--compare', nargs='+', metavar='QUERY',
                    help='only make mass_compare: the mass for each QUERY (applied on top of --selection), overlaid')
    args = ap.parse_args()
    base, out = os.path.expanduser(args.parquet), os.path.expanduser(args.output)
    os.makedirs(out, exist_ok=True)
    sel = 'pho_isEB == 1, dimu_resonance == 1' + (', ' + args.selection if args.selection else '')

    df, nfiles = load(base, args.selection)
    nev = len(df.groupby(['evt_run', 'evt_lumi', 'evt_event']))
    print('%d part files, %d candidates in %d events' % (nfiles, len(df), nev))
    print('mass quantiles (0, 1, 50, 99, 100 %%):', np.percentile(df.mass, [0, 1, 50, 99, 100]).round(3))
    print('dimu_mass quantiles:', np.percentile(df.dimu_mass, [0, 1, 50, 99, 100]).round(3))

    title = '2024 data, ParkingDoubleMuonLowMass0-7, mmg:\n' + textwrap.fill(sel, 85)
    mbins = np.linspace(4.2, 6.0, 91)
    if args.compare:
        mass_compare(df, args.compare, mbins, title, os.path.join(out, 'mass_compare'))
        return
    hist(df.mass.values, mbins, 'm($\\mu\\mu\\gamma$) [GeV]', title, os.path.join(out, 'mass'))
    mass_vs_mva(df, mbins, title, os.path.join(out, 'mass_mvaCuts'))
    vars_grid(df, title, os.path.join(out, 'vertex_pointing'))
    hist(df.phoMvaNoMu.values, np.linspace(-1, 1, 81), 'photon MVA (phoMvaNoMu)', title,
         os.path.join(out, 'phoMvaNoMu'))
    hist(df.phoMvaNoMu.values, np.linspace(-1, 1, 81), 'photon MVA (phoMvaNoMu)', title,
         os.path.join(out, 'phoMvaNoMu_log'), logy=True)

    n = len(df)
    rows = []
    for p in PATHS:
        fired = df['trg_' + p] == 1
        both = fired & (df['mu1_trg_' + p] == 1) & (df['mu2_trg_' + p] == 1)
        rows.append((p, int(fired.sum()), int(both.sum())))
    anyp = (df[['trg_' + p for p in PATHS]] == 1).any(axis=1).sum()
    rows.sort(key=lambda r: -r[1])
    lines = ['# HLT path counts: 2024 data, mmg, barrel photons', '',
             'Sample: `Parking2024` (`%s`, `mmg` table, %d part files)' % (args.parquet, nfiles), '',
             'Selection: `%s`' % sel.replace(', ', '`, `'), '',
             'Candidates: {:,} in {:,} events'.format(n, nev), '',
             '| HLT path | event fired (`trg_`) | % | fired and both muons matched (`mu1_trg_` and `mu2_trg_`) | % |',
             '|---|---:|---:|---:|---:|']
    for p, f, b in rows:
        lines.append('| {} | {:,} | {:.2f} | {:,} | {:.2f} |'.format(p, f, pct(f, n), b, pct(b, n)))
    lines += ['| **Any of the above** | **{:,}** | **{:.2f}** | | |'.format(int(anyp), pct(anyp, n)), '',
              'Percentages are relative to all selected candidates.', '']
    text = '\n'.join(lines)
    with open(os.path.join(out, 'hlt_counts.md'), 'w') as f:
        f.write(text)
    print(text)


if __name__ == '__main__':
    main()
