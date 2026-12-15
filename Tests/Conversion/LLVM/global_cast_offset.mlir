module attributes {llvm.data_layout = "e-p:64:64"} {
  tensorium.global external @word : i32 {initial_value = unit}
  tensorium.global external @byte : !tensorium.ptr<i8> {initial_value = #tensorium.global_address<@word as i8 bytes 5>}
}
