module attributes {llvm.data_layout = "e-p:64:64"} {
  tensorium.record_def @Bad [!tensorium.array<4, !tensorium.array<4, i32>>]
    {size = 8 : i64, alignment = 4 : i64, offsets = array<i64: 0>}
}
