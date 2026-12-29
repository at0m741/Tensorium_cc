module attributes {llvm.data_layout = "e-p:64:64-f32:64"} {
  func.func @clear(%base: !tensorium.ptr<f32>) {
    tensorium.zero_fill %base, 3 : !tensorium.ptr<f32>
    return
  }
}
