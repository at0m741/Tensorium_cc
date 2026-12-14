module attributes {llvm.data_layout = "e-p:64:64"} {
  tensorium.record_def @Item [i8, !tensorium.ptr<i8>]
    {size = 8 : i64, alignment = 4 : i64, offsets = array<i64: 0, 4>}
}
