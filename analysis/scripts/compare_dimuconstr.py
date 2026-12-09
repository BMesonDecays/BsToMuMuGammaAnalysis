#!/usr/bin/env python3
"""B mass of the gen-matched mmg candidates of B_s -> J/psi gamma, with and without the PDG-mass constraint
of the resonant dimuon (config/convert_jpsig_dimuconstr.yaml). Both samples: genMatched == 1 and dimu_resonance == 1 (in the
constrained sample this is the same as dimuMassConstrained == 1, apart from 17 psi(2S)/other candidates).

    python3 scripts/compare_dimuconstr.py [--parquet ~/bmmg/parquet_jpsig_dimuconstr] [--output ~/bmmg/results/jpsig_dimuconstr]
                                          [--selection "pho_isEB == 1 and phoMvaNoMu > 0.8"]

--selection: an extra pandas query applied to both samples (shown in the plot titles).

Plots (PNG and PDF): reconstructed mass, mass - gen B mass, pull (mass - gen B mass) / massErr, and the
per-candidate mass difference for the candidates present in both samples (same event, muons and photon).
Prints a table of the location/width figures and writes it to <output>/summary.json.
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

SAMPLES = [  # (dataset, legend label, colour: categorical slots 1 and 2 of the dataviz palette)
    ('BsToJPsiGamma_2022EE_dimuConstr1', 'J/psi mass constraint', '#257de0'),
    ('BsToJPsiGamma_2022EE_dimuConstr0', 'no constraint', '#f47230'),
]
KEYS = ['evt_run', 'evt_lumi', 'evt_event', 'mu1', 'mu2', 'pho']
COLS = KEYS + ['genMatched', 'mass', 'massErr', 'gen_B_mass', 'dimuMassConstrained', 'dimu_resonance',
               'pho_isEB', 'pho_mva', 'phoMvaNoMu', 'pho_r9', 'vtxProb', 'trg_DoubleMu4_3_LowMass']
TEXT, GRID = '#333333', '#e6e6e6'


def load(base, ds, selection=None):
    """Gen-matched candidates with a J/psi dimuon (dimu_resonance == 1) and the optional extra selection,
    the same selection in both samples."""
    files = sorted(glob.glob(os.path.join(base, ds, 'mmg', 'part-*.parquet')))
    df = pd.concat([pd.read_parquet(f, columns=COLS) for f in files], ignore_index=True)
    df = df[(df.genMatched == 1) & (df.dimu_resonance == 1)]
    if selection:
        df = df.query(selection)
    return df.reset_index(drop=True)


def sigma_eff(x, frac=0.6827):
    """Half-width of the smallest interval containing frac of the entries."""
    x = np.sort(np.asarray(x))
    n = int(np.ceil(frac * len(x)))
    w = x[n - 1:] - x[:len(x) - n + 1]
    return 0.5 * w.min()


def stats(x):
    q16, q25, q50, q75, q84 = np.percentile(x, [16, 25, 50, 75, 84])
    return {'n': int(len(x)), 'mean': float(np.mean(x)), 'median': float(q50), 'rms': float(np.std(x)),
            'sigma_eff': float(sigma_eff(x)), 'iqr_sigma': float((q75 - q25) / 1.349),
            'half_68_central': float((q84 - q16) / 2)}


def style(ax):
    for s in ('top', 'right'):
        ax.spines[s].set_visible(False)
    for s in ('left', 'bottom'):
        ax.spines[s].set_color('#999999')
    ax.tick_params(colors=TEXT, labelcolor=TEXT)
    ax.grid(axis='y', color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)


def overlay(dfs, var, bins, xlabel, title, out, fmt_stats, ratio=True):
    fig, axes = plt.subplots(2 if ratio else 1, 1, figsize=(7.5, 6.2 if ratio else 4.8), sharex=True,
                             gridspec_kw={'height_ratios': [3, 1]} if ratio else None)
    ax = axes[0] if ratio else axes
    hists = []
    for (ds, label, col), df in zip(SAMPLES, dfs):
        x = var(df)
        h, _ = np.histogram(x, bins=bins)
        dens = h / (h.sum() * np.diff(bins))
        hists.append((h, dens))
        ax.stairs(dens, bins, color=col, linewidth=2, label='%s  (%s)' % (label, fmt_stats(x)))
    ax.set_ylabel('candidates / bin (normalised)', color=TEXT)
    ax.set_title(title, color=TEXT, loc='left', fontsize=9.5)
    ax.legend(frameon=False, fontsize=8.5, labelcolor=TEXT, loc='upper left')
    style(ax)
    if ratio:
        (h1, d1), (h0, d0) = hists
        with np.errstate(divide='ignore', invalid='ignore'):
            r = d1 / d0
            err = r * np.sqrt(1 / h1 + 1 / h0)
        c = 0.5 * (bins[1:] + bins[:-1])
        ok = (h1 > 0) & (h0 > 0)
        axes[1].errorbar(c[ok], r[ok], yerr=err[ok], fmt='o', ms=3, color=TEXT, elinewidth=1)
        axes[1].axhline(1, color='#999999', linewidth=1)
        axes[1].set_ylabel('constr. / none', color=TEXT)
        axes[1].set_ylim(0, 2.5)
        style(axes[1])
        axes[1].set_xlabel(xlabel, color=TEXT)
    else:
        ax.set_xlabel(xlabel, color=TEXT)
    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(out + '.' + ext, dpi=150)
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--parquet', default='~/bmmg/parquet_jpsig_dimuconstr')
    ap.add_argument('--output', default='~/bmmg/results/jpsig_dimuconstr')
    ap.add_argument('--selection', help='extra pandas query for both samples, e.g. "pho_isEB == 1 and phoMvaNoMu > 0.8"')
    args = ap.parse_args()
    sel = 'gen-matched, dimu_resonance == 1' + (', ' + args.selection if args.selection else '')
    base, out = os.path.expanduser(args.parquet), os.path.expanduser(args.output)
    os.makedirs(out, exist_ok=True)

    dfs = [load(base, ds, args.selection) for ds, _, _ in SAMPLES]
    summary = {'selection': sel}
    for (ds, label, _), df in zip(SAMPLES, dfs):
        d = df.mass - df.gen_B_mass
        summary[ds] = {'mass': stats(df.mass), 'mass_minus_gen': stats(d),
                       'pull': stats(d / df.massErr), 'massErr_median': float(df.massErr.median()),
                       'frac_dimuMassConstrained': float(df.dimuMassConstrained.mean()),
                       'frac_outside_5p0_5p8': float(((df.mass < 5.0) | (df.mass > 5.8)).mean())}

    mev = lambda x: 'median %.1f MeV, $\\sigma_{eff}$ %.1f MeV' % (1e3 * np.median(x), 1e3 * sigma_eff(x))
    overlay(dfs, lambda df: df.mass, np.linspace(4.6, 6.2, 81), 'm($\\mu\\mu\\gamma$) [GeV]',
            'B$_s$ $\\to$ J/$\\psi\\gamma$ MC, ' + sel,
            os.path.join(out, 'mass'), lambda x: 'median %.3f GeV, $\\sigma_{eff}$ %.1f MeV'
            % (np.median(x), 1e3 * sigma_eff(x)))
    overlay(dfs, lambda df: df.mass - df.gen_B_mass, np.linspace(-0.6, 0.6, 81),
            'm($\\mu\\mu\\gamma$) $-$ m$_{gen}$(B) [GeV]', 'Mass resolution, ' + sel,
            os.path.join(out, 'mass_minus_gen'), mev)
    overlay(dfs, lambda df: (df.mass - df.gen_B_mass) / df.massErr, np.linspace(-6, 6, 81),
            '(m $-$ m$_{gen}$) / $\\sigma_m$', 'Pull, ' + sel, os.path.join(out, 'pull'),
            lambda x: 'median %.2f, $\\sigma_{eff}$ %.2f' % (np.median(x), sigma_eff(x)))
    overlay(dfs, lambda df: df.massErr, np.linspace(0, 0.3, 61), '$\\sigma_m$ (per-candidate mass error) [GeV]',
            'Per-candidate mass error, ' + sel, os.path.join(out, 'massErr'),
            lambda x: 'median %.1f MeV' % (1e3 * np.median(x)))

    # the same candidates in both samples: per-candidate effect of the constraint
    m = dfs[0].merge(dfs[1], on=KEYS, suffixes=('_c', '_n'))
    m = m[m.dimuMassConstrained_c == 1]
    dm = m.mass_c - m.mass_n
    better = (m.mass_c - m.gen_B_mass_c).abs() < (m.mass_n - m.gen_B_mass_n).abs()
    summary['common'] = {'n': int(len(m)), 'delta_mass': stats(dm), 'frac_closer_to_gen_with_constraint': float(better.mean())}
    fig, ax = plt.subplots(figsize=(7.5, 4.6))
    ax.hist(dm, bins=np.linspace(-0.3, 0.3, 121), histtype='step', color=SAMPLES[0][2], linewidth=2)
    ax.set_xlabel('m(constraint) $-$ m(no constraint) [GeV]', color=TEXT)
    ax.set_ylabel('candidates / 5 MeV', color=TEXT)
    ax.set_title('Same candidates in both samples (%d, constraint applied): median %.1f MeV, $\\sigma_{eff}$ %.1f MeV\n%s'
                 % (len(m), 1e3 * dm.median(), 1e3 * sigma_eff(dm), sel), color=TEXT, loc='left', fontsize=9.5)
    style(ax)
    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(os.path.join(out, 'delta_mass_common.' + ext), dpi=150)
    plt.close(fig)

    with open(os.path.join(out, 'summary.json'), 'w') as f:
        json.dump(summary, f, indent=1)
    rows = []
    for ds, label, _ in SAMPLES:
        s = summary[ds]
        rows.append({'sample': label, 'N': s['mass']['n'],
                     'median m [GeV]': '%.4f' % s['mass']['median'],
                     'median m-mgen [MeV]': '%.1f' % (1e3 * s['mass_minus_gen']['median']),
                     'sigma_eff [MeV]': '%.1f' % (1e3 * s['mass_minus_gen']['sigma_eff']),
                     'IQR/1.349 [MeV]': '%.1f' % (1e3 * s['mass_minus_gen']['iqr_sigma']),
                     'RMS [MeV]': '%.1f' % (1e3 * s['mass_minus_gen']['rms']),
                     'median massErr [MeV]': '%.1f' % (1e3 * s['massErr_median']),
                     'pull median': '%.2f' % s['pull']['median'], 'pull sigma_eff': '%.2f' % s['pull']['sigma_eff'],
                     'outside 5.0-5.8': '%.2f%%' % (100 * s['frac_outside_5p0_5p8'])})
    print(pd.DataFrame(rows).set_index('sample').T.to_string())
    c = summary['common']
    print('\ncommon candidates (constraint applied): %d; m(constr) - m(none): median %.1f MeV, sigma_eff %.1f MeV; '
          'closer to gen with the constraint: %.1f%%' % (c['n'], 1e3 * c['delta_mass']['median'],
                                                          1e3 * c['delta_mass']['sigma_eff'],
                                                          100 * c['frac_closer_to_gen_with_constraint']))
    print('plots in', out)


if __name__ == '__main__':
    main()
