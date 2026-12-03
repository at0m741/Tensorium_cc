module attributes {llvm.data_layout = "e-m:o-i64:64-i128:128-n32:64-S128", llvm.target_triple = "aarch64-apple-macosx13.0.0"} {
  tensorium.extern_func @printf : (!tensorium.ptr<i8>) -> i32 {sym_visibility = "private", variadic}
  func.func @str_cpy(%arg0: !tensorium.ptr<i8>, %arg1: !tensorium.ptr<i8>) -> !tensorium.ptr<i8> {
    %0 = tensorium.alloca : <i32>
    %c0_i32 = arith.constant 0 : i32
    tensorium.store %c0_i32, %0 : <i32>
    cf.br ^bb1
  ^bb1:  // 2 preds: ^bb0, ^bb2
    %1 = tensorium.load %0 : <i32>
    %2 = arith.extsi %1 : i32 to i64
    %3 = tensorium.ptr_offset %arg0[%2] : <i8>, i64
    %4 = tensorium.load %3 : <i8>
    %c0_i8 = arith.constant 0 : i8
    %5 = arith.cmpi ne, %4, %c0_i8 : i8
    cf.cond_br %5, ^bb2, ^bb3
  ^bb2:  // pred: ^bb1
    %6 = tensorium.load %0 : <i32>
    %7 = arith.extsi %6 : i32 to i64
    %8 = tensorium.ptr_offset %arg1[%7] : <i8>, i64
    %9 = tensorium.load %0 : <i32>
    %10 = arith.extsi %9 : i32 to i64
    %11 = tensorium.ptr_offset %arg0[%10] : <i8>, i64
    %12 = tensorium.load %11 : <i8>
    tensorium.store %12, %8 : <i8>
    %13 = tensorium.load %0 : <i32>
    %c1_i32 = arith.constant 1 : i32
    %14 = arith.addi %13, %c1_i32 : i32
    tensorium.store %14, %0 : <i32>
    cf.br ^bb1
  ^bb3:  // pred: ^bb1
    %15 = tensorium.load %0 : <i32>
    %16 = arith.extsi %15 : i32 to i64
    %17 = tensorium.ptr_offset %arg1[%16] : <i8>, i64
    %c0_i32_0 = arith.constant 0 : i32
    %18 = arith.trunci %c0_i32_0 : i32 to i8
    tensorium.store %18, %17 : <i8>
    return %arg1 : !tensorium.ptr<i8>
  }
  func.func @str_len(%arg0: !tensorium.ptr<i8>) -> i32 {
    %0 = tensorium.alloca : <i32>
    %c0_i32 = arith.constant 0 : i32
    tensorium.store %c0_i32, %0 : <i32>
    cf.br ^bb1
  ^bb1:  // 2 preds: ^bb0, ^bb2
    %1 = tensorium.load %0 : <i32>
    %2 = arith.extsi %1 : i32 to i64
    %3 = tensorium.ptr_offset %arg0[%2] : <i8>, i64
    %4 = tensorium.load %3 : <i8>
    %c0_i8 = arith.constant 0 : i8
    %5 = arith.cmpi ne, %4, %c0_i8 : i8
    cf.cond_br %5, ^bb2, ^bb3
  ^bb2:  // pred: ^bb1
    %6 = tensorium.load %0 : <i32>
    %c1_i32 = arith.constant 1 : i32
    %7 = arith.addi %6, %c1_i32 : i32
    tensorium.store %7, %0 : <i32>
    cf.br ^bb1
  ^bb3:  // pred: ^bb1
    %8 = tensorium.load %0 : <i32>
    return %8 : i32
  }
  func.func @main() -> i32 {
    %0 = tensorium.alloca : <!tensorium.array<20, i8>>
    %1 = tensorium.alloca : <!tensorium.array<5, i8>>
    %2 = tensorium.alloca : <!tensorium.array<13, i8>>
    %3 = tensorium.get_global @".tensorium.str.0" : <!tensorium.array<7, i8>>
    %4 = tensorium.array_decay %3 : <!tensorium.array<7, i8>> -> <i8>
    %5 = tensorium.get_global @".tensorium.str.1" : <!tensorium.array<6, i8>>
    %6 = tensorium.array_decay %5 : <!tensorium.array<6, i8>> -> <i8>
    %c42_i32 = arith.constant 42 : i32
    %7 = tensorium.call @printf(%4, %6, %c42_i32) : (!tensorium.ptr<i8>, !tensorium.ptr<i8>, i32) -> i32
    %8 = tensorium.get_global @".tensorium.array_init.0" : <!tensorium.array<13, i8>>
    %9 = tensorium.load %8 : <!tensorium.array<13, i8>>
    tensorium.store %9, %2 : <!tensorium.array<13, i8>>
    %10 = tensorium.array_decay %2 : <!tensorium.array<13, i8>> -> <i8>
    %11 = call @str_len(%10) : (!tensorium.ptr<i8>) -> i32
    %12 = tensorium.get_global @".tensorium.str.2" : <!tensorium.array<11, i8>>
    %13 = tensorium.array_decay %12 : <!tensorium.array<11, i8>> -> <i8>
    %14 = tensorium.call @printf(%13, %11) : (!tensorium.ptr<i8>, i32) -> i32
    %15 = tensorium.get_global @".tensorium.array_init.1" : <!tensorium.array<5, i8>>
    %16 = tensorium.load %15 : <!tensorium.array<5, i8>>
    tensorium.store %16, %1 : <!tensorium.array<5, i8>>
    %17 = tensorium.array_decay %1 : <!tensorium.array<5, i8>> -> <i8>
    %18 = tensorium.array_decay %0 : <!tensorium.array<20, i8>> -> <i8>
    %19 = call @str_cpy(%17, %18) : (!tensorium.ptr<i8>, !tensorium.ptr<i8>) -> !tensorium.ptr<i8>
    %20 = tensorium.get_global @".tensorium.str.3" : <!tensorium.array<13, i8>>
    %21 = tensorium.array_decay %20 : <!tensorium.array<13, i8>> -> <i8>
    %22 = tensorium.array_decay %0 : <!tensorium.array<20, i8>> -> <i8>
    %23 = tensorium.call @printf(%21, %22) : (!tensorium.ptr<i8>, !tensorium.ptr<i8>) -> i32
    %c0_i32 = arith.constant 0 : i32
    return %c0_i32 : i32
  }
  tensorium.global internal @".tensorium.str.0" : !tensorium.array<7, i8> {constant, initial_value = "%s %d\0A\00", sym_visibility = "private"}
  tensorium.global internal @".tensorium.str.1" : !tensorium.array<6, i8> {constant, initial_value = "Hello\00", sym_visibility = "private"}
  tensorium.global internal @".tensorium.array_init.0" : !tensorium.array<13, i8> {constant, initial_value = "Hello World\0A\00", sym_visibility = "private"}
  tensorium.global internal @".tensorium.str.2" : !tensorium.array<11, i8> {constant, initial_value = "size = %d\0A\00", sym_visibility = "private"}
  tensorium.global internal @".tensorium.array_init.1" : !tensorium.array<5, i8> {constant, initial_value = "Nais\00", sym_visibility = "private"}
  tensorium.global internal @".tensorium.str.3" : !tensorium.array<13, i8> {constant, initial_value = "new str = %s\00", sym_visibility = "private"}
}

