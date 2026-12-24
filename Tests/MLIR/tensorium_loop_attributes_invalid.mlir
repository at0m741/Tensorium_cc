// expected-error @+1 {{'tensorium.analyze' requires scf.for}}
module attributes {tensorium.analyze} {}

// -----

// expected-error @+1 {{'tensorium.preserve' requires scf.for}}
module attributes {tensorium.preserve} {}

// -----

// expected-error @+1 {{'tensorium.vectorize' requires scf.for}}
module attributes {tensorium.vectorize = #tensorium.vectorize} {}

// -----

func.func @bad_analyze() {
  %c0 = arith.constant 0 : index
  %c1 = arith.constant 1 : index
  // expected-error @+1 {{'tensorium.analyze' requires a unit attribute}}
  scf.for %i = %c0 to %c1 step %c1 {
  } {tensorium.analyze = 42 : i32}
  return
}

// -----

func.func @bad_preserve() {
  %c0 = arith.constant 0 : index
  %c1 = arith.constant 1 : index
  // expected-error @+1 {{'tensorium.preserve' requires a unit attribute}}
  scf.for %i = %c0 to %c1 step %c1 {
  } {tensorium.preserve = false}
  return
}

// -----

func.func @bad_vectorize() {
  %c0 = arith.constant 0 : index
  %c1 = arith.constant 1 : index
  // expected-error @+1 {{'tensorium.vectorize' requires #tensorium.vectorize}}
  scf.for %i = %c0 to %c1 step %c1 {
  } {tensorium.vectorize = 4 : i32}
  return
}

// -----

// expected-error @+1 {{vectorization width must be positive}}
#bad = #tensorium.vectorize<width = 0>

// -----

// expected-error @+1 {{vectorization width must be positive}}
#bad = #tensorium.vectorize<width = -4>
