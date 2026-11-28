#!/usr/bin/env python3
"""Analysis of the PhotonEnergyStudy output (photonEnergy_cfg.py): energy response E_x / E_gen of the B_s -> mu mu
gamma signal photon for the photon and supercluster energy estimates, in EB and EE, vs the generated and the
reconstructed transverse momentum.

    python3 photonEnergy.py OUTDIR file1.root [file2.root ...]          (LCG_108_cuda)

Writes OUTDIR/summary.txt (tables) and OUTDIR/*.png. Statistics per bin: median, mean and the peak (mode), from a
Gaussian fit to the core of the distribution (the regression predicts the most probable value, 2012.06888 Sec. 6.1).
"""
import os
import sys

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
import uproot

# estimator name -> (label, function of the dataframe)
ESTIMATORS = {
    'energy': ('energy() [regression2]', lambda d: d.energy),
    'scE': ('SC energy() = correctedEnergy()', lambda d: d.scE),
    'scRaw': ('SC rawEnergy() (+ preshower)', lambda d: d.scRawE + d.scPSE),
    'ecalPho': ('ecal_photons', lambda d: d.eEcalPho),
    'ecalStd': ('ecal_standard', lambda d: d.eEcalStd),
    'seed': ('SC seed()->energy()', lambda d: d.scSeedE),
    'e5x5': ('full5x5 e5x5', lambda d: d.e5x5),
}
PT_BINS = [0, 4, 5, 6, 8, 10, 12, 15, 20, 30, 60]
EXTRA = ('othEM', 'othNH', 'othCH')


def peak(x, n_iter=4, nsig=1.5):
    """Mode of x: mean of a Gaussian fitted to the core, iterated from the median."""
    from scipy.optimize import curve_fit
    x = np.asarray(x, float)
    x = x[np.isfinite(x)]
    if len(x) < 100:
        return np.nan
    mu, sd = np.median(x), 1.4826 * np.median(np.abs(x - np.median(x)))
    for _ in range(n_iter):
        sel = x[np.abs(x - mu) < nsig * sd]
        if len(sel) < 20:
            break
        h, e = np.histogram(sel, bins=30)
        c = 0.5 * (e[1:] + e[:-1])
        try:
            p, _ = curve_fit(lambda t, a, m, s: a * np.exp(-0.5 * ((t - m) / s) ** 2), c, h,
                             p0=[h.max(), mu, sd], sigma=np.sqrt(np.maximum(h, 1)))
        except RuntimeError:
            break
        mu, sd = p[1], abs(p[2])
    return mu


def load(files):
    df = pd.concat([uproot.open(f)['photonEnergy/t'].arrays(library='pd') for f in files], ignore_index=True)
    df['other'] = df[list(EXTRA)].sum(axis=1)
    df['region'] = np.where(np.abs(df.genEta) < 1.4442, 'EB', np.where(np.abs(df.genEta) > 1.566, 'EE', 'gap'))
    return df


def stats(r):
    r = r[np.isfinite(r)]
    return dict(n=len(r), median=np.median(r) if len(r) else np.nan, mean=r.mean() if len(r) else np.nan,
                peak=peak(r))


def binned(df, var, est, bins=PT_BINS):
    rows = []
    for lo, hi in zip(bins[:-1], bins[1:]):
        b = df[(df[var] >= lo) & (df[var] < hi)]
        r = (ESTIMATORS[est][1](b) / b.genE).to_numpy()
        rows.append(dict(lo=lo, hi=hi, **stats(r)))
    return pd.DataFrame(rows)


def main():
    out, files = sys.argv[1], sys.argv[2:]
    os.makedirs(out, exist_ok=True)
    df = load(files)
    m = df[df.matched == 1]
    lines = []

    def log(s=''):
        print(s)
        lines.append(s)

    log(f'signal photons: {len(df)}, matched (dR < 0.1): {len(m)}')
    log(f'candidate p4 type (3 = regression2): {m.p4type.value_counts().to_dict()}')
    log(f'energy() == regression2: {np.mean(np.isclose(m.energy, m.eReg2, rtol=1e-5)):.4f}, '
        f'SC energy() == correctedEnergy(): {np.mean(np.isclose(m.scE, m.scCorrE, rtol=1e-5)):.4f}, '
        f'SC rawEnergy == sum of rechits x fractions: {np.mean(np.isclose(m.scRawE, m.recHitSum, rtol=1e-3)):.4f}')

    # 1. efficiency and response vs gen pt, all estimators
    for reg in ('EB', 'EE'):
        g = df[df.region == reg]
        mr = m[m.region == reg]
        log(f'\n=== {reg}: response E_x / E_gen in bins of gen pt (median / peak / mean) ===')
        hdr = f'{"gen pt":>9} {"eff":>5} {"n":>6} ' + ' '.join(f'{k:>20}' for k in ESTIMATORS)
        log(hdr)
        tabs = {k: binned(mr, 'genPt', k) for k in ESTIMATORS}
        for i, (lo, hi) in enumerate(zip(PT_BINS[:-1], PT_BINS[1:])):
            ng = ((g.genPt >= lo) & (g.genPt < hi)).sum()
            n = tabs['energy']['n'][i]
            cells = ' '.join(f'{t['median'][i]:6.3f}/{t['peak'][i]:6.3f}/{t['mean'][i]:6.3f}' for t in tabs.values())
            log(f'{lo:4.0f}-{hi:<4.0f} {n / max(ng, 1):5.2f} {n:6d} {cells}')

    # 2. the same in bins of reco pt (no threshold bias from the selection, but migration the other way)
    for reg in ('EB', 'EE'):
        mr = m[m.region == reg]
        log(f'\n=== {reg}: response in bins of reco pt (median / peak) ===')
        tabs = {k: binned(mr, 'pt', k) for k in ('energy', 'scE', 'scRaw')}
        for i, (lo, hi) in enumerate(zip(PT_BINS[:-1], PT_BINS[1:])):
            log(f'{lo:4.0f}-{hi:<4.0f} {tabs['energy']['n'][i]:6d} ' +
                ' '.join(f'{k}: {t['median'][i]:6.3f}/{t['peak'][i]:6.3f}' for k, t in tabs.items()))

    # 3. the corrections applied: regression / raw, SC regression / raw, photon / SC regression, vs reco E_T
    log('\n=== correction factors vs reco E_T (median) ===')
    for reg in ('EB', 'EE'):
        mr = m[m.region == reg]
        raw = mr.scRawE + mr.scPSE
        for lo, hi in zip(PT_BINS[:-1], PT_BINS[1:]):
            b = (mr.pt >= lo) & (mr.pt < hi)
            if b.sum() < 20:
                continue
            log(f'{reg} {lo:4.0f}-{hi:<4.0f} n={b.sum():6d}  energy/raw {np.median((mr.energy / raw)[b]):.3f}  '
                f'scE/raw {np.median((mr.scE / raw)[b]):.3f}  energy/scE {np.median((mr.energy / mr.scE)[b]):.3f}  '
                f'raw/gen {np.median((raw / mr.genE)[b]):.3f}')

    # 4. other particles, pileup, R9, conversions, |eta|: energy() / E_gen
    #    (a) gen pt > 15 GeV: above the slimmedPhotons threshold, no selection bias (regression closure)
    #    (b) all matched photons (reco pt > 10 GeV, the analysis view): includes the threshold bias
    for title, sel in (('gen pt > 15 GeV', m.genPt > 15), ('all matched (reco pt > 10 GeV)', m.pt > 0)):
        log(f'\n=== energy() / E_gen, {title}: median / peak / mean, fraction ===')
        hi_ = m[sel]
        for reg in ('EB', 'EE'):
            h = hi_[hi_.region == reg]
            clean = (h.other < 0.5) & (h.genMuDR > 0.1)
            aeta = np.abs(h.genEta)
            cats = {
                'all': np.ones(len(h), bool),
                'other gen E < 0.5 GeV in window': h.other < 0.5,
                'other gen E > 2 GeV in window': h.other > 2,
                'muon dR < 0.1': h.genMuDR < 0.1,
                'clean (other < 0.5, muon dR > 0.1)': clean,
                'nPU < 35': h.nPU < 35,
                'nPU > 50': h.nPU > 50,
                'R9 > 0.9': h.r9 > 0.9,
                'R9 < 0.8': h.r9 < 0.8,
                'hasConversionTracks': h.hasConvTracks == 1,
            }
            if reg == 'EE':
                for lo, hi in ((1.566, 1.8), (1.8, 2.0), (2.0, 2.2), (2.2, 2.5)):
                    cats[f'clean, {lo} < |eta| < {hi}'] = clean & (aeta >= lo) & (aeta < hi)
            for name, c in cats.items():
                c = np.asarray(c)
                s = stats((h.energy / h.genE).to_numpy()[c])
                s2 = stats(((h.energy) / (h.genE + h.other)).to_numpy()[c])
                log(f'{reg} {name:36s} {s["median"]:.3f} / {s["peak"]:.3f} / {s["mean"]:.3f}  frac {c.mean():.3f}'
                    f'   [E/(E_gen+other): {s2["median"]:.3f} / {s2["peak"]:.3f}]')

    open(os.path.join(out, 'summary.txt'), 'w').write('\n'.join(lines) + '\n')

    # plots: response (peak and median) vs gen pt and vs reco pt
    centers = 0.5 * (np.array(PT_BINS[:-1]) + np.array(PT_BINS[1:]))
    for var, xl in (('genPt', 'generated $p_T$ [GeV]'), ('pt', 'reconstructed $p_T$ [GeV]')):
        fig, axes = plt.subplots(2, 2, figsize=(12, 9), sharex=True)
        for j, reg in enumerate(('EB', 'EE')):
            mr = m[m.region == reg]
            for k, (lab, _) in ESTIMATORS.items():
                t = binned(mr, var, k)
                ok = t['n'] >= 100
                axes[0, j].plot(centers[ok], t['peak'][ok], 'o-', label=lab)
                axes[1, j].plot(centers[ok], t['median'][ok], 'o-', label=lab)
            for i, s in enumerate(('peak', 'median')):
                axes[i, j].axhline(1, color='k', lw=0.8)
                axes[i, j].set_xscale('log')
                axes[i, j].set_ylabel(f'{s} of $E/E_{{gen}}$')
                axes[i, j].set_title(reg)
                axes[i, j].grid(alpha=0.3)
            axes[1, j].set_xlabel(xl)
        axes[0, 0].legend(fontsize=8)
        fig.tight_layout()
        fig.savefig(os.path.join(out, f'response_vs_{var}.png'), dpi=120)
        plt.close(fig)

    # efficiency vs gen pt
    fig, ax = plt.subplots(figsize=(6, 4.5))
    e = np.array(PT_BINS, float)
    for reg in ('EB', 'EE'):
        g = df[df.region == reg]
        n_all, _ = np.histogram(g.genPt, e)
        n_m, _ = np.histogram(g.genPt[g.matched == 1], e)
        ax.plot(centers, n_m / np.maximum(n_all, 1), 'o-', label=reg)
    ax.set_xscale('log')
    ax.set_xlabel('generated $p_T$ [GeV]')
    ax.set_ylabel('reconstruction efficiency (slimmedPhotons, $\\Delta R<0.1$)')
    ax.grid(alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(os.path.join(out, 'efficiency.png'), dpi=120)
    plt.close(fig)

    # response distributions in gen pt bins
    for reg in ('EB', 'EE'):
        mr = m[m.region == reg]
        fig, axes = plt.subplots(2, 3, figsize=(15, 8))
        for ax, (lo, hi) in zip(axes.flat, [(4, 6), (6, 8), (8, 10), (10, 15), (15, 30), (30, 60)]):
            b = mr[(mr.genPt >= lo) & (mr.genPt < hi)]
            for k in ('energy', 'scE', 'scRaw', 'ecalPho'):
                ax.hist(ESTIMATORS[k][1](b) / b.genE, bins=np.linspace(0.5, 1.5, 81), histtype='step',
                        label=ESTIMATORS[k][0], density=True)
            ax.axvline(1, color='k', lw=0.8)
            ax.set_title(f'{reg}, {lo} < gen $p_T$ < {hi} GeV (n={len(b)})')
            ax.set_xlabel('$E/E_{gen}$')
        axes[0, 0].legend(fontsize=7)
        fig.tight_layout()
        fig.savefig(os.path.join(out, f'response_dist_{reg}.png'), dpi=120)
        plt.close(fig)

    # correction factor energy / rawEnergy vs reco E_T, 2D
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.5))
    for ax, reg in zip(axes, ('EB', 'EE')):
        mr = m[m.region == reg]
        raw = mr.scRawE + mr.scPSE
        ax.hist2d(mr.pt, mr.energy / raw, bins=[np.linspace(0, 30, 61), np.linspace(0.9, 1.5, 121)], cmin=1,
                  cmap='viridis')
        for lab, y, c in (('energy/raw', mr.energy / raw, 'red'), ('scE/raw', mr.scE / raw, 'orange')):
            med = [np.median(y[(mr.pt >= lo) & (mr.pt < hi)]) if ((mr.pt >= lo) & (mr.pt < hi)).sum() > 20
                   else np.nan for lo, hi in zip(PT_BINS[:-1], PT_BINS[1:])]
            ax.plot(centers, med, 'o-', color=c, label=f'median {lab}')
        ax.set_xlim(8, 30)
        ax.set_xlabel('reconstructed $E_T$ [GeV]')
        ax.set_ylabel('energy() / rawEnergy')
        ax.set_title(f'{reg}: regression correction (training: $E_T$ > 5 GeV)')
        ax.legend(fontsize=8)
    fig.tight_layout()
    fig.savefig(os.path.join(out, 'correction_vs_et.png'), dpi=120)
    plt.close(fig)


if __name__ == '__main__':
    main()
