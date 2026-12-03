module {
  tensorium.extern_func @target : (i32) -> i32 {variadic, sym_visibility = "private"}
  func.func @invoke(%a: i32, %b: i8, %c: f32) {
    %r = tensorium.call @target(%a, %c) : (i32, f32) -> i32
    return
  }
}
