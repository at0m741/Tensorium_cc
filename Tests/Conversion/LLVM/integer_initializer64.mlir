module attributes {llvm.data_layout = "e-p:64:64"} {
  tensorium.global internal @values : !tensorium.array<4, i32> {initial_value = dense<[1, -3, 0, 0]> : tensor<4xi32>}
  func.func @clear(%base: !tensorium.ptr<i32>) {
    tensorium.zero_fill %base, 3 : !tensorium.ptr<i32>
    return
  }
}
