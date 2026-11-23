#!/usr/bin/env python3
"""Analysis of the ClusterCovStudy output (clusterCov_cfg.py): photons whose cluster position covariance is not
positive definite (MMGVertexFit input status 4), and two ways to recover them, judged by the cluster pulls of the
signal photons (residual from the generated photon line / error, along e_phi and e_theta):
  A. floor the eigenvalues of the scaled 2x2 covariance (plane perpendicular to the photon) at delta^2, for the
     degenerate matrices only (applied to all photons it inflates the errors of the good ones too);
  B. the covariance from all crystals of the 5x5 window (noZS covariancesXYZ) instead of the supercluster crystals.

    python3 clusterCov.py clusterCov.root          (LCG_108_cuda)
"""
import sys

import numpy as np
import pandas as pd
import uproot

SCALE = {1: (0.16, 0.165), 0: (0.20, 0.24)}   # (s_phi, s_theta) of the ntuplizer, EB / EE


def core_sigma(x, n_iter=3, nsig=2.0):
    from scipy.optimize import curve_fit
    x = np.asarray(x, float)
    x = x[np.isfinite(x)]
    mu, sd = np.median(x), 1.4826 * np.median(np.abs(x - np.median(x)))
    for _ in range(n_iter):
        sel = x[np.abs(x - mu) < nsig * sd]
        h, e = np.histogram(sel, bins=40)
        c = 0.5 * (e[1:] + e[:-1])
        p, _ = curve_fit(lambda t, a, m, s: a * np.exp(-0.5 * ((t - m) / s) ** 2), c, h, p0=[h.max(), mu, sd],
                         sigma=np.sqrt(np.maximum(h, 1)))
        mu, sd = p[1], abs(p[2])
    return sd


def s68(x):
    x = np.sort(np.asarray(x, float)[np.isfinite(x)])
    k = int(np.ceil(0.683 * len(x)))
    return 0.5 * np.min(x[k - 1:] - x[:len(x) - k + 1])


def floored(x, delta):
    v = np.stack([np.stack([x.sPP, x.sPT], -1), np.stack([x.sPT, x.sTT], -1)], -2)
    w, u = np.linalg.eigh(v)
    vf = u @ (np.maximum(w, delta ** 2)[..., None] * np.swapaxes(u, -1, -2))
    return vf[:, 0, 0], vf[:, 1, 1]


def pulls(x, vp, vt):
    return core_sigma(x.resPhi / np.sqrt(vp)), core_sigma(x.resTheta / np.sqrt(vt))


def main():
    pd.set_option('display.width', 200)
    d = uproot.open(sys.argv[1])['clusterCov/t'].arrays(library='pd')
    d['bad'] = d.status == 4
    d['kind'] = np.where(d.nW == 1, 'single crystal', np.where((d.nRowsW == 1) | (d.nColsW == 1), 'one row/column',
                                                                'other'))
    d['fullPD'] = (d.fPP > 0) & (d.fTT > 0) & (d.fPP * d.fTT - d.fPT ** 2 > 1e-6 * d.fPP * d.fTT)
    print('photons (pt > 5 GeV): %d, signal-matched %d' % (len(d), d.matched.sum()))
    print('\ninput status (0 ok, 1 no cluster hits, 4 covariance not positive definite) by signal match and EB/EE')
    print(pd.crosstab([d.matched, d.isEB], d.status, margins=True))
    b = d[d.bad]
    print('\nbad covariances: crystals contributing (supercluster crystals in the 5x5 window with w > 0) and whether '
          'the full 5x5 covariance is positive definite')
    print(pd.crosstab([b.isEB, b.kind], b.fullPD, margins=True))
    print('crystals of the supercluster: median %d; rechits in the 5x5 window: median %d; crystals with w > 0 in '
          'the full 5x5 window: median %d' % (b.nSCHits.median(), b.nRecHit.median(), b.nW5.median()))
    m = d[d.matched == 1]
    for e, name in [(1, 'EB'), (0, 'EE')]:
        x = m[m.isEB == e]
        good, bad = x[x.status == 0], x[x.bad]
        print('\n%s signal photons: %d good, %d bad (%.1f%%)' % (name, len(good), len(bad), 100 * len(bad) / len(x)))
        print('  residual s68 [mm] phi/theta: good %.1f / %.1f, bad %.1f / %.1f'
              % (10 * s68(good.resPhi), 10 * s68(good.resTheta), 10 * s68(bad.resPhi), 10 * s68(bad.resTheta)))
        print('  pulls of the good photons, current errors: %.2f / %.2f' % pulls(good, good.sPP, good.sTT))
        for delta in [0.15, 0.2, 0.25, 0.3, 0.35, 0.4]:
            print('  A, floor %.1f mm on the bad ones: pulls %.2f / %.2f' % ((10 * delta,) + pulls(bad, *floored(bad, delta))))
        sp, st = SCALE[e]
        gf, bf = good[good.fullPD], bad[bad.fullPD]
        print('  B, full 5x5 with the same factors: bad %.2f / %.2f, good %.2f / %.2f'
              % (pulls(bf, sp ** 2 * bf.fPP, st ** 2 * bf.fTT) + pulls(gf, sp ** 2 * gf.fPP, st ** 2 * gf.fTT)))


if __name__ == '__main__':
    main()
