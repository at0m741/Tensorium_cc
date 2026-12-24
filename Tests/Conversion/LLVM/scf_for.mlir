module attributes {
  llvm.data_layout = "e-p:64:64-i64:64-n32:64-S128"
} {
  func.func @main() -> i32 {
    %zero = arith.constant 0 : i32
    %one = arith.constant 1 : i32
    %four = arith.constant 4 : i32

    %sum = scf.for %i = %zero to %four step %one
        iter_args(%acc = %zero) -> (i32) : i32 {
      %next = arith.addi %acc, %i : i32
      scf.yield %next : i32
    } {tensorium.analyze}

    %six = arith.constant 6 : i32
    %status = arith.subi %sum, %six : i32

    return %status : i32
  }
}
