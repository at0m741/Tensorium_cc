module attributes {llvm.data_layout = "e-p:32:32"} {
  func.func @invoke(%format: !tensorium.ptr<i8>, %value: i32) -> i32 {
    %result = tensorium.call @printf(%format, %value) : (!tensorium.ptr<i8>, i32) -> i32
    tensorium.call @record(%value) : (i32) -> ()
    return %result : i32
  }
  tensorium.extern_func @printf : (!tensorium.ptr<i8>) -> i32 {variadic, sym_visibility = "private"}
  tensorium.extern_func @record : (i32) -> () {variadic, sym_visibility = "private"}
}
