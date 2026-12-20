#pragma once
// Current [linalg.algs.blas1.givens] return values, using the scaled
// real / complex xLARTG algorithms in the vendored Kokkos stdBLAS.
namespace std {
inline namespace __cxc_blas {
inline namespace __p1673_version_0 {
namespace linalg {
template<class Real> struct setup_givens_rotation_result {
    Real c, s, r;
};
template<class Real> struct setup_givens_rotation_result<complex<Real>> {
    Real c;
    complex<Real> s, r;
};

template<class Real>
setup_givens_rotation_result<Real> setup_givens_rotation(Real a, Real b) noexcept {
    setup_givens_rotation_result<Real> result;
    setup_givens_rotation(a, b, result.c, result.s, result.r);
    return result;
}
template<class Real>
setup_givens_rotation_result<complex<Real>>
setup_givens_rotation(complex<Real> a, complex<Real> b) noexcept {
    setup_givens_rotation_result<complex<Real>> result;
    setup_givens_rotation(a, b, result.c, result.s, result.r);
    return result;
}
}
}
}
}
