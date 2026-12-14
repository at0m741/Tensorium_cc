module attributes {llvm.data_layout = "e-p:64:64"} {
  tensorium.record_def @A [!tensorium.record<@B>]
    {size = 4 : i64, alignment = 4 : i64, offsets = array<i64: 0>}
  tensorium.record_def @B [!tensorium.array<2, !tensorium.record<@A>>]
    {size = 8 : i64, alignment = 4 : i64, offsets = array<i64: 0>}
}
