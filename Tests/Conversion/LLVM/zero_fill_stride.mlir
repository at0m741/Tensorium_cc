module attributes {llvm.data_layout = "e-p:64:64-i32:64"} {
  func.func @clear(%base: !tensorium.ptr<i32>) {
    tensorium.zero_fill %base, 3 : !tensorium.ptr<i32>
    return
  }
}
