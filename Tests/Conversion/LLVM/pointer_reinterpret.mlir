module attributes {llvm.data_layout = "e-p:32:32"} {
  tensorium.global external @word : i32 {initial_value = unit}
  tensorium.global external @byte : !tensorium.ptr<i8> {initial_value = #tensorium.global_address<@word as i8 bytes 1>}
  func.func @bytes(%p: !tensorium.ptr<i32>) -> !tensorium.ptr<i8> {
    %b = tensorium.ptr_cast %p {reinterpret} : <i32> -> <i8>
    return %b : !tensorium.ptr<i8>
  }
}
