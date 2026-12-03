module {
  func.func @clear(%base: !tensorium.ptr<i32>) {
    tensorium.zero_fill %base, -1 : !tensorium.ptr<i32>
    return
  }
}
