.pragma library

// Okumura-Hata (suburban) path loss model.

function params(fHz, txHeightM, rxHeightM) {
    const fMHz = fHz / 1e6
    if (!(fMHz > 0))
        return null

    const logF = Math.log10(fMHz)
    const logHb = Math.log10(txHeightM)

    const aHm = (1.1 * logF - 0.7) * rxHeightM - (1.56 * logF - 0.8)
    const A = 69.55 + 26.16 * logF - 13.82 * logHb - aHm
    const B = 44.9 - 6.55 * logHb
    const suburbanCorrection = 2 * Math.pow(Math.log10(fMHz / 28), 2) + 5.4

    return { a: A - suburbanCorrection, b: B }
}

function pathLossDb(fHz, distanceM, txHeightM, rxHeightM) {
    const p = params(fHz, txHeightM, rxHeightM)
    if (!p)
        return NaN
    const dKm = Math.max(distanceM, 10) / 1000
    return p.a + p.b * Math.log10(dKm)
}

function rangeM(fHz, ptxDbm, thresholdDbm, txHeightM, rxHeightM, totalGainDb) {
    const p = params(fHz, txHeightM, rxHeightM)
    if (!p || Number.isNaN(ptxDbm) || Number.isNaN(thresholdDbm))
        return 0

    const maxPathLoss = ptxDbm - thresholdDbm + totalGainDb
    const exponent = (maxPathLoss - p.a) / p.b
    return Math.min(1000 * Math.pow(10, exponent), 100000)
}
