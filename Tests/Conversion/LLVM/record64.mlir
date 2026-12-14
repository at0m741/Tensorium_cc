module attributes {llvm.data_layout = "e-p:64:64-i64:64"} {
  tensorium.record_def @Wrapper [i8, !tensorium.record<@Value>]
    {alignment = 8 : i64, size = 24 : i64, offsets = array<i64: 0, 8>}
  tensorium.record_def @Value [i64, !tensorium.array<9, i8>]
    {is_union, alignment = 8 : i64, size = 16 : i64, offsets = array<i64: 0, 0>}
  func.func @read(%p: !tensorium.ptr<!tensorium.record<@Wrapper>>) -> i64 {
    %u = tensorium.field_addr %p[1] : <!tensorium.record<@Wrapper>> -> <!tensorium.record<@Value>>
    %a = tensorium.field_addr %u[0] : <!tensorium.record<@Value>> -> <i64>
    %v = tensorium.load %a : <i64>
    return %v : i64
  }
}
