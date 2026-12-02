module attributes {llvm.data_layout = "e-p:64:64"} {
  tensorium.global internal @bytes : !tensorium.array<4, i8> {constant, initial_value = "A\00B\00"}
  tensorium.global internal @empty : !tensorium.array<1, i8> {constant, initial_value = "\00"}
  func.func @address() -> !tensorium.ptr<!tensorium.array<4, i8>> {
    %address = tensorium.get_global @bytes : !tensorium.ptr<!tensorium.array<4, i8>>
    return %address : !tensorium.ptr<!tensorium.array<4, i8>>
  }
}
