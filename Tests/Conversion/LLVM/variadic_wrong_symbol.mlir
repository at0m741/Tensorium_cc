module {
  func.func private @target(i32) -> i32
  func.func @invoke(%a: i32, %b: i8, %c: f32) {
    %r = tensorium.call @target(%a) : (i32) -> i32
    return
  }
}
