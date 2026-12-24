module {
  func.func @kernel() {
    %lb = arith.constant 0 : index
    %ub = arith.constant 64 : index
    %step = arith.constant 1 : index

    scf.for %i = %lb to %ub step %step {
      scf.yield
    } {
      tensorium.analyze,
      tensorium.preserve,
      tensorium.vectorize = #tensorium.vectorize<width = 4>
    }

    // An omitted width leaves the choice to the planner.
    scf.for %i = %lb to %ub step %step {
    } {tensorium.vectorize = #tensorium.vectorize}

    // Widths need not be powers of two.
    scf.for %i = %lb to %ub step %step {
    } {tensorium.vectorize = #tensorium.vectorize<width = 3>}

    return
  }
}
