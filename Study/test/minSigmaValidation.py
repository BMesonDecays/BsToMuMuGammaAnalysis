#!/usr/bin/env python3
"""Validation of MMGVertexFit's clusterMinSigma on the fit (report.md 2026-11-23): the mmg candidates of the local
MINIAOD test file ntuplized with clusterMinSigma=0,0 ('off') and 0.25,0.40 ('on'), converted with
minSigma_convert.yaml. Candidates are matched by event and candidate index (the candidates are the same; only the
fit of the photons with a degenerate cluster covariance changes).

Groups of gen-matched candidates: 'regular' (photon input OK without the option) and 'recovered' (input status 4
without the option, fitted with it), barrel and endcap. Compared: fit convergence, mass residual (core, s68, tails),
mass pull, vertex probability, decay-vertex residuals and pulls, ct pull; the regular candidates must be identical
in both runs. Also the effect on all (not gen-matched) candidates, i.e. on the combinatorial background.

    python3 minSigmaValidation.py [--out DIR]      (LCG_108_cuda; figures in DIR)
"""
import argparse
import os
import sys

import numpy as np
import pandas as pd

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'analysis'))
from bmmg_ana import io  # noqa: E402

import matplotlib  # noqa: E402
matplotlib.use('Agg')
import matplotlib.pyplot as plt  # noqa: E402

BASE = '/eos/user/s/sslawins/bmmg/note_inputs/minsigma/parquet'
KEY = ['evt_run', 'evt_lumi', 'evt_event', 'cand_idx']
PRESEL = ('fitOK == 1 and vtxProb > 1e-3 and mu1_trg_DoubleMu4_3_LowMass == 1 and mu2_trg_DoubleMu4_3_LowMass == 1 '
          'and not (dimu_mass > 0.97 and dimu_mass < 1.07) and not (dimu_mass > 2.90 and dimu_mass < 3.20) '
          'and not (dimu_mass > 3.55 and dimu_mass < 3.75) and (dimu_mass < 0.70 or dimu_mass > 0.85)')
PRESEL_COLS = ['mu1_trg_DoubleMu4_3_LowMass', 'mu2_trg_DoubleMu4_3_LowMass', 'dimu_mass']
COLS = ['fitOK', 'mass', 'massErr', 'prefitMass', 'vtxProb', 'gen_B_mass', 'genMatched', 'pho_isEB',
        'pho_fitInputStatus', 'svX', 'svY', 'svZ', 'svXErr', 'svYErr', 'svZErr', 'gen_svX', 'gen_svY', 'gen_svZ',
        'ct3D', 'ct3DErr', 'gen_B_ct3D', 'trg_DoubleMu4_3_LowMass', 'dimu_resonance'] + PRESEL_COLS


def presel(x, suffix=''):
    """the analysis preselection (analysis_v3.yaml) on the columns with the given suffix"""
    y = x[[c for c in x.columns if c.endswith(suffix)]] if suffix else x
    if suffix:
        y = y.rename(columns=lambda c: c[:-len(suffix)])
    return y.query(PRESEL)


def window_and_sidebands(m):
    return ((m > 5.15) & (m < 5.60)).sum(), (((m > 4.5) & (m < 5.0)) | ((m > 5.75) & (m < 6.5))).sum()


def core_sigma(x, n_iter=3, nsig=2.0):
    from scipy.optimize import curve_fit
    x = np.asarray(x, float)
    x = x[np.isfinite(x)]
    if len(x) < 30:
        return np.nan, np.nan
    mu, sd = np.median(x), 1.4826 * np.median(np.abs(x - np.median(x)))
    for _ in range(n_iter):
        sel = x[np.abs(x - mu) < nsig * sd]
        h, e = np.histogram(sel, bins=40)
        c = 0.5 * (e[1:] + e[:-1])
        try:
            p, _ = curve_fit(lambda t, a, m, s: a * np.exp(-0.5 * ((t - m) / s) ** 2), c, h, p0=[h.max(), mu, sd],
                             sigma=np.sqrt(np.maximum(h, 1)))
        except RuntimeError:
            break
        mu, sd = p[1], abs(p[2])
    return mu, sd


def s68(x):
    x = np.sort(np.asarray(x, float)[np.isfinite(x)])
    if len(x) < 10:
        return np.nan
    k = int(np.ceil(0.683 * len(x)))
    return 0.5 * np.min(x[k - 1:] - x[:len(x) - k + 1])


def summary(x):
    """fit-quality numbers of a set of fitted candidates"""
    r = (x.mass - x.gen_B_mass) * 1e3
    r0 = (x.prefitMass - x.gen_B_mass) * 1e3
    out = {'N': len(x), 'core [MeV]': core_sigma(r)[1], 's68 [MeV]': s68(r), '|dm|>100 [%]': 100 * np.mean(np.abs(r) > 100),
           'prefit core': core_sigma(r0)[1], 'prefit s68': s68(r0),
           'mass pull': core_sigma((x.mass - x.gen_B_mass) / x.massErr)[1],
           'P<1e-3 [%]': 100 * np.mean(x.vtxProb <= 1e-3), 'P<0.01 [%]': 100 * np.mean(x.vtxProb <= 0.01)}
    for c in 'XYZ':
        out['s68 d%s [um]' % c.lower()] = 1e4 * s68(x['sv' + c] - x['gen_sv' + c])
    out['vtx pull x'] = core_sigma((x.svX - x.gen_svX) / x.svXErr)[1]
    out['vtx pull z'] = core_sigma((x.svZ - x.gen_svZ) / x.svZErr)[1]
    out['ct pull'] = core_sigma((x.ct3D - x.gen_B_ct3D) / x.ct3DErr)[1]
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', default='/eos/user/s/sslawins/bmmg/note_inputs/minsigma')
    args = ap.parse_args()
    off = io.load(BASE, 'minsigma_off', 'mmg', COLS).set_index(KEY)
    on = io.load(BASE, 'minsigma_on', 'mmg', COLS).set_index(KEY)
    assert off.index.equals(on.index) or set(off.index) == set(on.index), 'different candidates in the two runs'
    on = on.loc[off.index]
    d = off.join(on, rsuffix='_on')
    pd.set_option('display.width', 250)
    pd.set_option('display.float_format', lambda v: '%.3g' % v)

    print('=== all candidates: input status without the option -> fitted with it')
    print(pd.crosstab([d.pho_isEB, d.pho_fitInputStatus], [d.fitOK, d.fitOK_on], margins=True))
    reg = d[d.pho_fitInputStatus == 0]
    same = np.isclose(reg.mass, reg.mass_on, rtol=0, atol=1e-6, equal_nan=True)
    print('\nregular candidates with an identical fitted mass in both runs: %d of %d' % (same.sum(), len(reg)))

    g = d[d.genMatched == 1]
    print('\n=== gen-matched candidates')
    print(pd.crosstab([g.pho_isEB, g.pho_fitInputStatus], [g.fitOK, g.fitOK_on], margins=True))
    rows = {}
    for eb, name in [(1, 'EB'), (0, 'EE')]:
        x = g[g.pho_isEB == eb]
        regx = x[(x.pho_fitInputStatus == 0) & (x.fitOK == 1)]
        rec = x[(x.pho_fitInputStatus == 4) & (x.fitOK_on == 1)]
        rec = rec[[c + '_on' for c in COLS]].rename(columns=lambda c: c[:-3])
        rows[name + ' regular'] = summary(regx)
        rows[name + ' recovered'] = summary(rec)
        n_before = (x.fitOK == 1).sum()
        n_after = (x.fitOK_on == 1).sum()
        print('%s: fitted gen-matched candidates %d -> %d (+%.1f%%); with vtxProb > 1e-3: %d -> %d (+%.1f%%)'
              % (name, n_before, n_after, 100 * (n_after / n_before - 1), ((x.fitOK == 1) & (x.vtxProb > 1e-3)).sum(),
                 ((x.fitOK_on == 1) & (x.vtxProb_on > 1e-3)).sum(),
                 100 * (((x.fitOK_on == 1) & (x.vtxProb_on > 1e-3)).sum() / ((x.fitOK == 1) & (x.vtxProb > 1e-3)).sum() - 1)))
    t = pd.DataFrame(rows).T
    print('\n=== fit quality of the gen-matched candidates (regular: option off; recovered: option on)')
    print(t.to_string())
    t.to_csv(os.path.join(args.out, 'validation.csv'))

    # signal after the analysis preselection, in the signal window
    rows = []
    for eb, name in [(1, 'EB'), (0, 'EE'), (None, 'all')]:
        x = g if eb is None else g[g.pho_isEB == eb]
        a, b_ = presel(x[[c for c in COLS]]), presel(x[[c + '_on' for c in COLS]], '_on')
        wa, wb = window_and_sidebands(a.mass)[0], window_and_sidebands(b_.mass)[0]
        rows.append([name, len(a), len(b_), wa, wb, 100 * (wb / wa - 1)])
    print('\n=== gen-matched signal after the preselection: candidates and in the window [5.15, 5.60], off -> on')
    print(pd.DataFrame(rows, columns=['region', 'presel off', 'presel on', 'window off', 'window on', 'window gain [%]']).to_string(index=False))

    # data: sideband candidates after the preselection
    try:
        doff = io.load(BASE, 'data_minsigma_off', 'mmg', COLS[:1] + ['mass', 'vtxProb', 'pho_isEB', 'pho_fitInputStatus'] + PRESEL_COLS)
        don = io.load(BASE, 'data_minsigma_on', 'mmg', COLS[:1] + ['mass', 'vtxProb', 'pho_isEB', 'pho_fitInputStatus'] + PRESEL_COLS)
    except FileNotFoundError:
        doff = None
    if doff is not None:
        print('\n=== data (2022C parking, one file): preselected candidates in the sidebands, off -> on')
        rows = []
        for eb, name in [(1, 'EB'), (0, 'EE'), (None, 'all')]:
            a = presel(doff if eb is None else doff[doff.pho_isEB == eb])
            b_ = presel(don if eb is None else don[don.pho_isEB == eb])
            sa, sb = window_and_sidebands(a.mass)[1], window_and_sidebands(b_.mass)[1]
            rows.append([name, sa, sb, 100 * (sb / sa - 1), (b_.pho_fitInputStatus == 4).sum()])
        print(pd.DataFrame(rows, columns=['region', 'sidebands off', 'sidebands on', 'gain [%]', 'recovered']).to_string(index=False))

    # background: all candidates not gen-matched
    b = d[d.genMatched != 1]
    print('\nnot gen-matched candidates fitted: %d -> %d (+%.1f%%)' % ((b.fitOK == 1).sum(), (b.fitOK_on == 1).sum(),
                                                                       100 * ((b.fitOK_on == 1).sum() / (b.fitOK == 1).sum() - 1)))

    # figures: mass residual and vertex probability, regular vs recovered
    fig, axes = plt.subplots(2, 2, figsize=(13, 10))
    for row, (eb, name) in enumerate([(1, 'EB'), (0, 'EE')]):
        x = g[g.pho_isEB == eb]
        regx = x[(x.pho_fitInputStatus == 0) & (x.fitOK == 1)]
        rec = x[(x.pho_fitInputStatus == 4) & (x.fitOK_on == 1)]
        ax = axes[row, 0]
        bins = np.linspace(-0.6, 0.6, 61)
        ax.hist(regx.mass - regx.gen_B_mass, bins=bins, density=True, histtype='step', lw=2, label='regular (%d)' % len(regx))
        ax.hist(rec.mass_on - rec.gen_B_mass_on, bins=bins, density=True, histtype='step', lw=2, label='recovered, fit (%d)' % len(rec))
        ax.hist(rec.prefitMass_on - rec.gen_B_mass_on, bins=bins, density=True, histtype='step', lw=1, ls='--',
                label='recovered, before the fit')
        ax.set_xlabel(r'$m - m_\mathrm{gen}$ [GeV] (%s)' % name)
        ax.legend(fontsize=10)
        ax = axes[row, 1]
        bins = np.linspace(0, 1, 26)
        ax.hist(regx.vtxProb, bins=bins, density=True, histtype='step', lw=2, label='regular')
        ax.hist(rec.vtxProb_on, bins=bins, density=True, histtype='step', lw=2, label='recovered')
        ax.set_xlabel(r'$P_\mathrm{vtx}$ (%s)' % name)
        ax.set_yscale('log')
        ax.legend(fontsize=10)
    fig.tight_layout()
    path = os.path.join(args.out, 'validation.png')
    fig.savefig(path)
    print('figure:', path)


if __name__ == '__main__':
    main()
