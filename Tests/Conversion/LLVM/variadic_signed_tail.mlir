module {
  tensorium.extern_func @target : (i32) -> i32 {variadic, sym_visibility = "private"}
  func.func @invoke(%tag: i32, %value: si32) {
    %result = tensorium.call @target(%tag, %value) : (i32, si32) -> i32
    return
  }
}
