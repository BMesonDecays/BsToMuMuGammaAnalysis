#!/usr/bin/env python3
"""Residual energy correction of the (unconverted) photons from the B_s -> mu mu gamma signal MC.

    python3 scripts/photon_scale.py [--parquet DIR] [--dataset BsToMuMuGamma_2022] [--output results/photon_scale]
                                    [--study FILE.root ...] [--bootstrap 50]

The photon energy (energy() = regression2 of slimmedPhotons) of the signal photon is high by ~0.3% in EB and by
2-6% in EE, growing with |eta| (Study/test/photonEnergy.py, report.md 2026-11-28). The map holds
k = E_reco / E_gen at the peak (core Gaussian fit of the response) in bins of the RECONSTRUCTED pt and the
supercluster |eta|; the photon is corrected by E -> E / k before the kinematic fit (RadiativeAnalysis,
photonScaleMap). The bins are in reco pt: binned in gen pt, the slimmedPhotons pt > 10 GeV threshold selects
upward fluctuations and the response near the threshold is not a property of the photon but of the selection.

Input: the mmg table of the signal MC, gen-matched photons (pho_genFromSignalB == 1), one entry per photon and
event. Optional --study: PhotonEnergyStudy ntuples (Study/test/photonEnergy_cfg.py), the same photons without the
candidate selection (fit, vtxProb), drawn for comparison.

Estimator: the peak (mode) is used, not the median, because it moves the B_s mass peak to m(B_s); the median is
pulled up by the high tail (energy of other particles in the cluster) and over-corrects EE by ~10 MeV in the
mass. Errors: stat from a bootstrap, syst from the core window of the fit (1.0 and 2.0 sigma instead of 1.5).

Output (--output): photon_scale.json (bmmg_ana.convscale.ScaleMap: variables pho_pt and abs(pho_scEta)),
photon_scale.csv, scale_vs_pt.png, response_closure.png (with --study), mass_closure.png, mass_closure.csv.
"""
import argparse
import os
import sys

import numpy as np
import pandas as pd

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from bmmg_ana import io  # noqa: E402
from bmmg_ana import plotting  # noqa: E402
from bmmg_ana.convscale import ScaleMap  # noqa: E402

import matplotlib.pyplot as plt  # noqa: E402

PT_EDGES = [10., 12., 15., 20., 100.]
ETA_EDGES = [0., 0.8, 1.479, 2.0, 2.2, 2.5]
MIN_PHOTONS = 300
M_BS = 5.36693
M_MU = 0.1056584


def core_peak(x, nsig=1.5, n_iter=4, min_n=100):
    """Mode of x: mean of a Gaussian fitted to the core (|x - mu| < nsig sigma), iterated from the median."""
    from scipy.optimize import curve_fit
    x = np.asarray(x, float)
    x = x[np.isfinite(x)]
    if len(x) < min_n:
        return np.nan
    mu, sd = np.median(x), 1.4826 * np.median(np.abs(x - np.median(x)))
    for _ in range(n_iter):
        sel = x[np.abs(x - mu) < nsig * sd]
        if len(sel) < 20:
            return np.nan
        h, e = np.histogram(sel, bins=30)
        c = 0.5 * (e[1:] + e[:-1])
        try:
            p, _ = curve_fit(lambda t, a, m, s: a * np.exp(-0.5 * ((t - m) / s) ** 2), c, h,
                             p0=[h.max(), mu, sd], sigma=np.sqrt(np.maximum(h, 1)))
        except RuntimeError:
            return np.nan
        if not (np.isfinite(p[1]) and abs(p[1] - mu) < 2 * sd):
            return np.nan
        mu, sd = p[1], abs(p[2])
    return mu


def bins_of(pt, abseta):
    ip = np.clip(np.searchsorted(PT_EDGES, pt, side='right') - 1, 0, len(PT_EDGES) - 2)
    ie = np.clip(np.searchsorted(ETA_EDGES, abseta, side='right') - 1, 0, len(ETA_EDGES) - 2)
    return ip, ie


def load_signal(base, dataset):
    cols = ['pho_index', 'pho_genFromSignalB', 'pho_pt', 'pho_eta', 'pho_phi', 'pho_energy', 'pho_scEta',
            'gen_pho1_pt', 'gen_pho1_eta', 'prefitMass', 'mass', 'mu1_genFromSignalB', 'mu2_genFromSignalB'] + \
           ['mu%d_%s' % (i, v) for i in (1, 2) for v in ('pt', 'eta', 'phi')]
    df = io.load(base, dataset, 'mmg', cols=cols, query='pho_genFromSignalB == 1')
    df['genE'] = df.gen_pho1_pt * np.cosh(df.gen_pho1_eta)
    df['r'] = df.pho_energy / df.genE
    df['abseta'] = df.pho_scEta.abs()
    return df


def load_study(files):
    import uproot
    df = pd.concat([uproot.open(f)['photonEnergy/t'].arrays(['matched', 'energy', 'genE', 'pt', 'scEta'], library='pd')
                    for f in files], ignore_index=True)
    df = df[df.matched == 1].copy()
    df['r'] = df.energy / df.genE
    df['abseta'] = df.scEta.abs()
    return df


def measure(photons, n_boot, rng):
    """Peak, stat, syst, median and n in every (pt, |eta|) bin; status 0 ok, 1 fit failed, 2 too few photons."""
    ip, ie = bins_of(photons.pho_pt.values, photons.abseta.values)
    shape = (len(PT_EDGES) - 1, len(ETA_EDGES) - 1)
    out = {k: np.full(shape, np.nan) for k in ('scale', 'stat', 'syst', 'median', 'n')}
    status = np.zeros(shape, int)
    for a in range(shape[0]):
        for b in range(shape[1]):
            r = photons.r.values[(ip == a) & (ie == b)]
            out['n'][a, b] = len(r)
            out['median'][a, b] = np.median(r) if len(r) else np.nan
            if len(r) < MIN_PHOTONS:
                status[a, b] = 2
                continue
            k = core_peak(r)
            if not np.isfinite(k):
                status[a, b] = 1
                continue
            boot = [core_peak(rng.choice(r, len(r))) for _ in range(n_boot)]
            out['scale'][a, b] = k
            out['stat'][a, b] = np.nanstd(boot)
            out['syst'][a, b] = np.nanmax([abs(core_peak(r, nsig=s) - k) for s in (1.0, 2.0)])
    # bins without a measurement: the bin below in pt, else the |eta| slice inclusive in pt
    filled = []
    for a in range(shape[0]):
        for b in range(shape[1]):
            if status[a, b] == 0:
                continue
            below = [x for x in range(a - 1, -1, -1) if status[x, b] == 0]
            if below:
                src = below[0]
                for key in ('scale', 'stat', 'syst'):
                    out[key][a, b] = out[key][src, b]
            else:
                r = photons.r.values[ie == b]
                out['scale'][a, b], out['stat'][a, b], out['syst'][a, b] = core_peak(r), 0., 0.
            filled.append([a, b])
    return out, status, filled


def prefit_mass(df, k):
    """mu mu gamma mass with the photon momentum divided by k (array)."""
    def p4(pt, eta, phi, m):
        px, py, pz = pt * np.cos(phi), pt * np.sin(phi), pt * np.sinh(eta)
        return np.array([px, py, pz, np.sqrt(px ** 2 + py ** 2 + pz ** 2 + m ** 2)])
    t = p4(df.mu1_pt.values, df.mu1_eta.values, df.mu1_phi.values, M_MU) + \
        p4(df.mu2_pt.values, df.mu2_eta.values, df.mu2_phi.values, M_MU) + \
        p4(df.pho_pt.values, df.pho_eta.values, df.pho_phi.values, 0.) / np.asarray(k)
    return np.sqrt(np.maximum(t[3] ** 2 - t[0] ** 2 - t[1] ** 2 - t[2] ** 2, 0.))


def plot_scale(res, status, study, path):
    fig, axes = plt.subplots(1, len(ETA_EDGES) - 1, figsize=(4.2 * (len(ETA_EDGES) - 1), 4.5), sharey=True)
    x = 0.5 * (np.array(PT_EDGES[1:]) + np.array(PT_EDGES[:-1]))
    x[-1] = 30.   # last bin: draw at 30 GeV
    xe = [x - np.array(PT_EDGES[:-1]), np.minimum(np.array(PT_EDGES[1:]), 40.) - x]
    for b, ax in enumerate(axes):
        ok = status[:, b] == 0
        tot = np.hypot(res['stat'][:, b], res['syst'][:, b])
        ax.fill_between(x, res['scale'][:, b] - tot, res['scale'][:, b] + tot, color='C0', alpha=0.2, step=None)
        ax.errorbar(x[ok], res['scale'][ok, b], yerr=res['stat'][ok, b], xerr=[xe[0][ok], xe[1][ok]], fmt='o',
                    color='C0', label='peak (map)')
        ax.plot(x, res['median'][:, b], 's--', color='C1', mfc='none', label='median')
        if study is not None:
            ax.plot(x + 0.4, study['scale'][:, b], 'v', color='C2', label='no candidate selection')
        ax.axhline(1., color='gray', lw=0.8)
        ax.set_title(r'$%.3g \leq |\eta_{SC}| < %.3g$' % (ETA_EDGES[b], ETA_EDGES[b + 1]), fontsize=14)
        ax.set_xlabel(r'reco $p_T^\gamma$ [GeV]', fontsize=14)
        ax.set_xlim(9., 41.)
    axes[0].set_ylabel(r'$k = E_{reco}/E_{gen}$ (peak)', fontsize=14)
    axes[0].set_ylim(0.98, 1.08)
    axes[0].legend(fontsize=11)
    fig.tight_layout()
    plotting.save(fig, path)


def plot_mass(df, k, path):
    m0, m1 = df.prefitMass.values, prefit_mass(df, k)
    regions = [('EB', df.abseta < 1.479), ('EE', df.abseta >= 1.479), (r'$|\eta_{SC}| > 2.2$', df.abseta >= 2.2)]
    fig, axes = plt.subplots(1, 3, figsize=(15, 4.8))
    rows = []
    for (name, sel), ax in zip(regions, axes):
        sel = sel.values
        for m, lab, c in ((m0, 'uncorrected', 'C1'), (m1, r'$E/k$', 'C0')):
            v = m[sel]
            v = v[(v > 4.8) & (v < 5.9)]
            pk = core_peak(v)
            ax.hist(v, bins=110, range=(4.8, 5.9), histtype='step', color=c, label='%s: peak %.4f' % (lab, pk))
            rows.append({'region': name.strip('$'), 'mass': lab.strip('$'), 'peak': pk, 'median': np.median(v),
                         'n': len(v)})
        ax.axvline(M_BS, color='gray', ls=':')
        ax.set_title(name, fontsize=14)
        ax.set_xlabel(r'pre-fit $m_{\mu\mu\gamma}$ [GeV]', fontsize=14)
        ax.legend(fontsize=11)
    fig.tight_layout()
    plotting.save(fig, path)
    return pd.DataFrame(rows)


def plot_response(df, k, path):
    """Peak of E/(k E_gen) vs reco pt per |eta| bin, on the PhotonEnergyStudy photons (no candidate selection):
    closure of the map on an independent sample."""
    ip, ie = bins_of(df.pho_pt.values, df.abseta.values)
    r = df.r.values / k
    x = 0.5 * (np.array(PT_EDGES[1:]) + np.array(PT_EDGES[:-1]))
    x[-1] = 30.
    fig, ax = plt.subplots(figsize=(7, 5))
    for b in range(len(ETA_EDGES) - 1):
        y = [core_peak(r[(ip == a) & (ie == b)]) for a in range(len(PT_EDGES) - 1)]
        ax.plot(x, y, 'o-', label=r'$%.3g \leq |\eta_{SC}| < %.3g$' % (ETA_EDGES[b], ETA_EDGES[b + 1]))
    ax.axhline(1., color='gray', lw=0.8)
    ax.set_ylim(0.97, 1.03)
    ax.set_xlim(9., 41.)
    ax.set_xlabel(r'reco $p_T^\gamma$ [GeV]', fontsize=14)
    ax.set_ylabel(r'peak of $E_{reco}/(k\,E_{gen})$', fontsize=14)
    ax.legend(fontsize=10)
    plotting.save(fig, path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--parquet', default='/eos/user/s/sslawins/bmmg/parquet_v3')
    ap.add_argument('--dataset', default='BsToMuMuGamma_2022')
    ap.add_argument('--output', default='results/photon_scale')
    ap.add_argument('--study', nargs='*', default=[], help='PhotonEnergyStudy ntuples (comparison)')
    ap.add_argument('--bootstrap', type=int, default=50)
    ap.add_argument('--seed', type=int, default=1)
    args = ap.parse_args()
    os.makedirs(args.output, exist_ok=True)
    rng = np.random.default_rng(args.seed)

    df = load_signal(args.parquet, args.dataset)
    # one entry per photon and event (a photon enters several candidates with different dimuons)
    photons = df.drop_duplicates(['evt_run', 'evt_lumi', 'evt_event', 'pho_index'])
    print('gen-matched candidates %d, photons %d' % (len(df), len(photons)))
    res, status, filled = measure(photons, args.bootstrap, rng)

    study = sp = None
    if args.study:
        sp = load_study(args.study).rename(columns={'pt': 'pho_pt'})
        study, _, _ = measure(sp, 0, rng)

    variables = [{'name': 'pt', 'expr': 'pho_pt', 'edges': PT_EDGES},
                 {'name': 'abseta', 'expr': 'abs(pho_scEta)', 'edges': ETA_EDGES}]
    allr = photons.r.values
    smap = ScaleMap(variables, res['scale'], res['stat'], status, syst=res['syst'],
                    inclusive={'s': float(core_peak(allr)), 's_err': 0.},
                    info={'what': 'photon energy response k = E_reco / E_gen at the peak (core Gaussian fit), '
                                  'binned in RECO pt; correct E -> E / k (no iteration)',
                          'sample': '%s/%s mmg, pho_genFromSignalB == 1' % (args.parquet, args.dataset),
                          'estimator': 'core_peak(nsig=1.5); syst: nsig 1.0 / 2.0', 'binning': 'reco',
                          'filled': filled, 'fill_from': 'pt', 'n': res['n'].tolist(),
                          'median': res['median'].tolist()})
    smap.to_json(os.path.join(args.output, 'photon_scale.json'))

    rows = []
    for a in range(len(PT_EDGES) - 1):
        for b in range(len(ETA_EDGES) - 1):
            rows.append({'pt_lo': PT_EDGES[a], 'pt_hi': PT_EDGES[a + 1], 'abseta_lo': ETA_EDGES[b],
                         'abseta_hi': ETA_EDGES[b + 1], 'n': int(res['n'][a, b]), 'k': res['scale'][a, b],
                         'stat': res['stat'][a, b], 'syst': res['syst'][a, b], 'median': res['median'][a, b],
                         'status': status[a, b],
                         'k_study': study['scale'][a, b] if study is not None else np.nan})
    table = pd.DataFrame(rows)
    table.to_csv(os.path.join(args.output, 'photon_scale.csv'), index=False)
    with pd.option_context('display.width', 200, 'display.float_format', '{:.4f}'.format):
        print(table.to_string(index=False))

    ip, ie = bins_of(df.pho_pt.values, df.abseta.values)
    k = res['scale'][ip, ie]
    plot_scale(res, status, study, os.path.join(args.output, 'scale_vs_pt.png'))
    if sp is not None:
        plot_response(sp, res['scale'][bins_of(sp.pho_pt.values, sp.abseta.values)],
                      os.path.join(args.output, 'response_closure.png'))
    sig = df[(df.mu1_genFromSignalB == 1) & (df.mu2_genFromSignalB == 1)]
    sel = ((df.mu1_genFromSignalB == 1) & (df.mu2_genFromSignalB == 1)).values
    mass = plot_mass(sig, k[sel], os.path.join(args.output, 'mass_closure.png'))
    mass.to_csv(os.path.join(args.output, 'mass_closure.csv'), index=False)
    print('\npre-fit mass of the gen-matched candidates (m(B_s) = %.5f):' % M_BS)
    print(mass.to_string(index=False, float_format='{:.4f}'.format))


if __name__ == '__main__':
    main()
