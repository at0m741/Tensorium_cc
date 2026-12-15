module {
  tensorium.global external @word : i32 {initial_value = unit}
  tensorium.global external @byte : !tensorium.ptr<i8> {initial_value = #tensorium.global_address<@word[1] as i8 bytes 1>}
}
