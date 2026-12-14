#pragma once
#include "pointer_transform.hpp"
namespace neptune::pointer_transform {
// Supplied matching local reference, decoder_inverse.prove_inverse:
// structural cancellation of reversible RCX arithmetic in both directions.
// This is not a handful of sampled round trips and never executes code bytes.
bool prove_inverse(const Program& decoder,const Program& encoder);
}
