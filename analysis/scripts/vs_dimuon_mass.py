#!/usr/bin/env python3
"""B mass error m - m_gen versus the dimuon mass before the constraint (dimu_mass), with and without the J/psi
mass constraint. Gen-matched candidates with dimu_resonance == 1 (J/psi window 2.9-3.3 GeV), plus an optional
extra selection for both samples (config/convert_jpsig_dimuconstr.yaml).

    python3 scripts/vs_dimuon_mass.py [--selection "pho_isEB == 1 and phoMvaNoMu > 0.8"] [--output DIR]

Plots (PNG and PDF): profile (median, sigma_eff, far-tail fraction of m - m_gen and the dimu_mass distribution) in
bins of dimu_mass, and the 2D distribution of m - m_gen versus dimu_mass for each sample. Table: <output>/vs_dimuon_mass.csv
"""
import argparse
import glob
import os

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.colors import LogNorm  # noqa: E402
import numpy as np  # noqa: E402
import pandas as pd  # noqa: E402

SAMPLES = [('BsToJPsiGamma_2022EE_dimuConstr1', 'J/psi mass constraint', '#257de0'),
           ('BsToJPsiGamma_2022EE_dimuConstr0', 'no constraint', '#f47230')]
COLS = ['genMatched', 'dimu_resonance', 'pho_isEB', 'phoMvaNoMu', 'pho_mva', 'pho_r9', 'vtxProb', 'mass',
        'gen_B_mass', 'dimu_mass', 'gen_dimuonMass', 'fitDimuonMass', 'trg_DoubleMu4_3_LowMass']
JPSI = 3.0969
TEXT, GRID = '#333333', '#e6e6e6'


def load(base, ds, selection):
    fs = sorted(glob.glob(os.path.join(base, ds, 'mmg', 'part-*.parquet')))
    df = pd.concat([pd.read_parquet(f, columns=COLS) for f in fs], ignore_index=True)
    df = df[(df.genMatched == 1) & (df.dimu_resonance == 1)]
    if selection:
        df = df.query(selection)
    df = df.assign(d=df.mass - df.gen_B_mass)
    return df.reset_index(drop=True)


def sigma_eff(x, frac=0.6827):
    x = np.sort(np.asarray(x))
    if len(x) < 20:
        return np.nan
    n = int(np.ceil(frac * len(x)))
    return 0.5 * (x[n - 1:] - x[:len(x) - n + 1]).min()


def style(ax):
    for s in ('top', 'right'):
        ax.spines[s].set_visible(False)
    for s in ('left', 'bottom'):
        ax.spines[s].set_color('#999999')
    ax.tick_params(colors=TEXT, labelcolor=TEXT)
    ax.grid(axis='y', color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)


def save(fig, out, name):
    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(os.path.join(out, name + '.' + ext), dpi=150)
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--parquet', default='~/bmmg/parquet_jpsig_dimuconstr')
    ap.add_argument('--output', default='~/bmmg/results/jpsig_dimuconstr/barrel_mvaNoMu0p8')
    ap.add_argument('--selection', default='pho_isEB == 1 and phoMvaNoMu > 0.8',
                    help='extra pandas query for both samples ("" for none)')
    args = ap.parse_args()
    base, out = os.path.expanduser(args.parquet), os.path.expanduser(args.output)
    os.makedirs(out, exist_ok=True)
    sel = 'gen-matched, dimu_resonance == 1' + (', ' + args.selection if args.selection else '')
    dfs = [load(base, ds, args.selection) for ds, _, _ in SAMPLES]

    edges = np.linspace(2.9, 3.3, 21)   # the J/psi window in 20 MeV bins
    centres = 0.5 * (edges[1:] + edges[:-1])
    rows = []
    for (ds, label, _), df in zip(SAMPLES, dfs):
        idx = np.digitize(df.dimu_mass, edges) - 1
        for i, c in enumerate(centres):
            g = df.d[idx == i]
            rows.append({'sample': label, 'dimu_mass': c, 'N': len(g), 'median_MeV': 1e3 * g.median(),
                         'sigma_eff_MeV': 1e3 * sigma_eff(g), 'far_tail_pct': 100 * (g.abs() > 0.3).mean()})
    tab = pd.DataFrame(rows)
    tab.to_csv(os.path.join(out, 'vs_dimuon_mass.csv'), index=False)

    # profile
    fig, axes = plt.subplots(4, 1, figsize=(7.5, 10), sharex=True, gridspec_kw={'height_ratios': [1.2, 2, 2, 1.5]})
    df0 = dfs[0]
    axes[0].hist(df0.dimu_mass, bins=edges, histtype='step', color='#555555', linewidth=2)
    axes[0].set_ylabel('candidates', color=TEXT)
    axes[0].set_title('m $-$ m$_{gen}$(B) versus the dimuon mass before the constraint\n' + sel,
                      color=TEXT, loc='left', fontsize=9.5)
    for _, label, col in SAMPLES:
        t = tab[tab['sample'] == label]
        axes[1].plot(t.dimu_mass, t.median_MeV, 'o-', color=col, linewidth=2, ms=5, label=label)
        axes[2].plot(t.dimu_mass, t.sigma_eff_MeV, 'o-', color=col, linewidth=2, ms=5, label=label)
        axes[3].plot(t.dimu_mass, t.far_tail_pct, 'o-', color=col, linewidth=2, ms=5, label=label)
    axes[1].axhline(0, color='#999999', linewidth=1)
    axes[1].set_ylabel('median m $-$ m$_{gen}$ [MeV]', color=TEXT)
    axes[2].set_ylabel('$\\sigma_{eff}$(m $-$ m$_{gen}$) [MeV]', color=TEXT)
    axes[3].set_ylabel('|m $-$ m$_{gen}$| > 0.3 GeV [%]', color=TEXT)
    axes[3].set_xlabel('dimuon mass before the constraint, dimu_mass [GeV]', color=TEXT)
    axes[1].legend(frameon=False, fontsize=9, labelcolor=TEXT, loc='upper left')
    for ax in axes:
        ax.axvline(JPSI, color='#999999', linewidth=1, linestyle='--')
        style(ax)
    axes[0].text(JPSI, axes[0].get_ylim()[1] * 0.92, ' m$_{J/\\psi}$', color=TEXT, fontsize=8, va='top')
    save(fig, out, 'vs_dimuon_mass_profile')

    # 2D
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.8), sharey=True)
    ybins = np.linspace(-0.4, 0.4, 81)
    for ax, (ds, label, _), df in zip(axes, SAMPLES, dfs):
        h = ax.hist2d(df.dimu_mass, df.d, bins=[edges, ybins], cmap='Blues', norm=LogNorm(), cmin=1)
        ax.axvline(JPSI, color='#999999', linewidth=1, linestyle='--')
        ax.axhline(0, color='#999999', linewidth=1)
        ax.set_title(label, color=TEXT, loc='left', fontsize=11)
        ax.set_xlabel('dimu_mass (before the constraint) [GeV]', color=TEXT)
        r = np.corrcoef(df.dimu_mass, df.d.clip(-0.4, 0.4))[0, 1]
        ax.text(0.02, 0.96, 'correlation %.2f' % r, transform=ax.transAxes, color=TEXT, fontsize=9, va='top')
        fig.colorbar(h[3], ax=ax, label='candidates')
        style(ax)
        ax.grid(False)
    axes[0].set_ylabel('m $-$ m$_{gen}$(B) [GeV]', color=TEXT)
    fig.suptitle(sel, color=TEXT, fontsize=9.5, x=0.01, ha='left')
    save(fig, out, 'vs_dimuon_mass_2d')

    pd.set_option('display.width', 200)
    wide = tab.pivot(index='dimu_mass', columns='sample', values=['N', 'median_MeV', 'sigma_eff_MeV', 'far_tail_pct'])
    print(wide.round(1).to_string())
    for (ds, label, _), df in zip(SAMPLES, dfs):
        slope = np.polyfit(df.dimu_mass - JPSI, df.d, 1)[0] if len(df) else np.nan
        core = df[df.d.abs() < 0.3]
        print('%-22s N %d  correlation(dimu_mass, m - m_gen) %.3f; slope (|d| < 0.3) d(m)/d(m_mumu) = %.2f'
              % (label, len(df), np.corrcoef(df.dimu_mass, df.d.clip(-0.4, 0.4))[0, 1],
                 np.polyfit(core.dimu_mass - JPSI, core.d, 1)[0]))
    print('plots in', out)


if __name__ == '__main__':
    main()
