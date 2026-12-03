module attributes {llvm.data_layout = "e-p:32:32"} {
  func.func @clear(%base: !tensorium.ptr<i64>) {
    tensorium.zero_fill %base, 1073741824 : !tensorium.ptr<i64>
    return
  }
}
