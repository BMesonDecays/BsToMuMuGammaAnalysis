#!/usr/bin/env python3
"""Barrel photons only: mass resolution with/without the J/psi mass constraint, and the photon MVA scores
(pho_mva, phoMvaNoMu) in regions of m - m_gen. Gen-matched candidates with dimu_resonance == 1 and
pho_isEB == 1 in both samples (config/convert_jpsig_dimuconstr.yaml).

    python3 scripts/tails_barrel_mva.py [--parquet ~/bmmg/parquet_jpsig_dimuconstr] [--output ~/bmmg/results/jpsig_dimuconstr/barrel]
"""
import argparse
import glob
import json
import os

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
import pandas as pd  # noqa: E402

SAMPLES = [('1', 'J/psi mass constraint', '#257de0'), ('0', 'no constraint', '#f47230')]
KEYS = ['evt_run', 'evt_lumi', 'evt_event', 'mu1', 'mu2', 'pho']
COLS = KEYS + ['genMatched', 'dimu_resonance', 'pho_isEB', 'mass', 'prefitMass', 'gen_B_mass', 'pho_pt',
               'gen_pho1_pt', 'pho_r9', 'pho_mva', 'phoMvaNoMu', 'pho_tightId', 'phoTightIdNoMu', 'vtxProb',
               'trg_DoubleMu4_3_LowMass']
# regions of m - m_gen [GeV], ordered low -> high; colours: blue ramp (low), neutral (core), orange ramp (high)
REGIONS = [('far low  (< -0.3)', -np.inf, -0.3, '#1757ac'), ('near low (-0.3, -0.05)', -0.3, -0.05, '#84b9f3'),
           ('core     (|d| < 0.05)', -0.05, 0.05, '#555555'), ('near high (0.05, 0.3)', 0.05, 0.3, '#f9b48f'),
           ('far high (> 0.3)', 0.3, np.inf, '#c2501a')]
TEXT, GRID = '#333333', '#e6e6e6'


def load(base, tag, selection=None):
    fs = sorted(glob.glob(os.path.join(base, 'BsToJPsiGamma_2022EE_dimuConstr%s' % tag, 'mmg', 'part-*.parquet')))
    df = pd.concat([pd.read_parquet(f, columns=COLS) for f in fs], ignore_index=True)
    df = df[(df.genMatched == 1) & (df.dimu_resonance == 1) & (df.pho_isEB == 1)].copy()
    if selection:
        df = df.query(selection).copy()
    df['d'] = df.mass - df.gen_B_mass
    df['region'] = pd.cut(df.d, [r[1] for r in REGIONS] + [np.inf], labels=[r[0] for r in REGIONS], right=False)
    return df.reset_index(drop=True)


def sigma_eff(x, frac=0.6827):
    x = np.sort(np.asarray(x))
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
    ap.add_argument('--output', default='~/bmmg/results/jpsig_dimuconstr/barrel')
    ap.add_argument('--selection', help='extra pandas query for both samples, e.g. "trg_DoubleMu4_3_LowMass == 1"')
    args = ap.parse_args()
    base, out = os.path.expanduser(args.parquet), os.path.expanduser(args.output)
    os.makedirs(out, exist_ok=True)
    dfs = {tag: load(base, tag, args.selection) for tag, _, _ in SAMPLES}
    summary = {}
    title = 'Mass resolution, gen-matched, dimu_resonance == 1, photon in barrel'
    if args.selection:
        title = title + ',\n' + args.selection

    # 1. resolution, barrel only
    bins = np.linspace(-0.6, 0.6, 81)
    fig, axes = plt.subplots(2, 1, figsize=(7.5, 6.2), sharex=True, gridspec_kw={'height_ratios': [3, 1]})
    hs = []
    for tag, label, col in SAMPLES:
        df = dfs[tag]
        q25, q75 = np.percentile(df.d, [25, 75])
        summary[label] = {'n': len(df), 'median_d_MeV': 1e3 * df.d.median(), 'sigma_eff_MeV': 1e3 * sigma_eff(df.d),
                          'iqr_sigma_MeV': 1e3 * (q75 - q25) / 1.349, 'rms_MeV': 1e3 * df.d.std(),
                          'far_low_pct': 100 * (df.d < -0.3).mean(), 'far_high_pct': 100 * (df.d > 0.3).mean()}
        h, _ = np.histogram(df.d, bins=bins)
        hs.append(h)
        axes[0].stairs(h / (h.sum() * np.diff(bins)), bins, color=col, linewidth=2,
                       label='%s  (median %.1f MeV, $\\sigma_{eff}$ %.1f MeV)'
                       % (label, summary[label]['median_d_MeV'], summary[label]['sigma_eff_MeV']))
    axes[0].set_ylabel('candidates / bin (normalised)', color=TEXT)
    axes[0].set_title(title, color=TEXT, loc='left', fontsize=11)
    axes[0].legend(frameon=False, fontsize=8.5, labelcolor=TEXT, loc='upper left')
    style(axes[0])
    h1, h0 = hs
    with np.errstate(divide='ignore', invalid='ignore'):
        r = (h1 / h1.sum()) / (h0 / h0.sum())
        e = r * np.sqrt(1 / h1 + 1 / h0)
    c = 0.5 * (bins[1:] + bins[:-1])
    ok = (h1 > 0) & (h0 > 0)
    axes[1].errorbar(c[ok], r[ok], yerr=e[ok], fmt='o', ms=3, color=TEXT, elinewidth=1)
    axes[1].axhline(1, color='#999999', linewidth=1)
    axes[1].set_ylim(0, 2.5)
    axes[1].set_ylabel('constr. / none', color=TEXT)
    axes[1].set_xlabel('m($\\mu\\mu\\gamma$) $-$ m$_{gen}$(B) [GeV]', color=TEXT)
    style(axes[1])
    save(fig, out, 'mass_minus_gen_barrel')

    # 2. photon MVA per region
    for var, xlabel in (('pho_mva', 'photon ID MVA (pho_mva)'),
                        ('phoMvaNoMu', 'photon ID MVA, candidate muons removed from isolation (phoMvaNoMu)')):
        fig, axes = plt.subplots(1, 2, figsize=(12, 4.6), sharey=True)
        mbins = np.linspace(-1, 1, 51)
        for ax, (tag, label, _) in zip(axes, SAMPLES):
            df = dfs[tag]
            for name, lo, hi, col in REGIONS:
                x = df.loc[df.region == name, var]
                ax.hist(x, bins=mbins, density=True, histtype='step', linewidth=2, color=col,
                        label='%s: N %d, median %.2f' % (name.split('(')[0].strip(), len(x), x.median()))
            ax.set_title(label, color=TEXT, loc='left', fontsize=11)
            ax.set_xlabel(xlabel, color=TEXT, fontsize=9)
            ax.set_yscale('log')
            ax.set_ylim(top=ax.get_ylim()[1] * 6)   # headroom for the legend
            ax.legend(frameon=False, fontsize=8, labelcolor=TEXT, loc='upper left', title='region of m $-$ m$_{gen}$',
                      title_fontsize=8)
            style(ax)
        axes[0].set_ylabel('candidates (normalised)', color=TEXT)
        save(fig, out, var + '_by_region')

    # 3. tables: MVA per region, and the effect of MVA cuts
    rows = []
    for tag, label, _ in SAMPLES:
        df = dfs[tag]
        for name, *_ in REGIONS:
            g = df[df.region == name]
            rows.append({'sample': label, 'region': name, 'N': len(g), 'frac %': 100 * len(g) / len(df),
                         'pho_mva median': g.pho_mva.median(), 'pho_mva q16': g.pho_mva.quantile(.16),
                         'phoMvaNoMu median': g.phoMvaNoMu.median(), 'phoMvaNoMu q16': g.phoMvaNoMu.quantile(.16),
                         'tightId %': 100 * g.pho_tightId.mean(), 'tightIdNoMu %': 100 * g.phoTightIdNoMu.mean(),
                         'r9 median': g.pho_r9.median(), 'reco/gen pho pT': (g.pho_pt / g.gen_pho1_pt).median()})
    tab = pd.DataFrame(rows)
    pd.set_option('display.width', 250)
    print(tab.round(3).to_string(index=False))
    tab.to_csv(os.path.join(out, 'mva_by_region.csv'), index=False)

    cuts = []
    for tag, label, _ in SAMPLES:
        df = dfs[tag]
        for var in ('pho_mva', 'phoMvaNoMu'):
            for cut in (-1.0, 0.0, 0.5, 0.7, 0.8, 0.9):
                g = df[df[var] > cut]
                q25, q75 = np.percentile(g.d, [25, 75])
                cuts.append({'sample': label, 'var': var, 'cut': cut, 'eff %': 100 * len(g) / len(df),
                             'core eff %': 100 * ((g.d.abs() < 0.05).sum() / (df.d.abs() < 0.05).sum()),
                             'far tail %': 100 * (g.d.abs() > 0.3).mean(),
                             'sigma_eff MeV': 1e3 * sigma_eff(g.d), 'IQR/1.349 MeV': 1e3 * (q75 - q25) / 1.349,
                             'RMS MeV': 1e3 * g.d.std()})
    ctab = pd.DataFrame(cuts)
    print()
    print(ctab.round(2).to_string(index=False))
    ctab.to_csv(os.path.join(out, 'mva_cuts.csv'), index=False)

    print()
    print(pd.DataFrame(summary).round(2).to_string())
    with open(os.path.join(out, 'summary.json'), 'w') as f:
        json.dump(summary, f, indent=1)
    print('plots in', out)


if __name__ == '__main__':
    main()
