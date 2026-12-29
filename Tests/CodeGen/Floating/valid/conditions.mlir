module attributes {llvm.data_layout = "e-m:o-i64:64-i128:128-n32:64-S128", llvm.target_triple = "arm64-apple-macosx13.0.0"} {
  func.func @classify(%arg0: f64) -> i32 {
    %cst = arith.constant 0.000000e+00 : f64
    %0 = arith.cmpf une, %arg0, %cst : f64
    cf.cond_br %0, ^bb1, ^bb2
  ^bb1:  // pred: ^bb0
    %c1_i32 = arith.constant 1 : i32
    return %c1_i32 : i32
  ^bb2:  // pred: ^bb0
    %c0_i32 = arith.constant 0 : i32
    return %c0_i32 : i32
  }
  func.func @main() -> i32 {
    %0 = tensorium.alloca : <i32>
    %1 = tensorium.alloca : <f32>
    %2 = tensorium.alloca : <f64>
    %3 = tensorium.alloca : <i32>
    %4 = tensorium.alloca : <f32>
    %cst = arith.constant 0.000000e+00 : f64
    %5 = call @classify(%cst) : (f64) -> i32
    %c0_i32 = arith.constant 0 : i32
    %6 = arith.cmpi ne, %5, %c0_i32 : i32
    %true = arith.constant true
    cf.cond_br %6, ^bb2(%true : i1), ^bb1
  ^bb1:  // pred: ^bb0
    %cst_0 = arith.constant 0.000000e+00 : f64
    %7 = arith.negf %cst_0 : f64
    %8 = call @classify(%7) : (f64) -> i32
    %c0_i32_1 = arith.constant 0 : i32
    %9 = arith.cmpi ne, %8, %c0_i32_1 : i32
    cf.br ^bb2(%9 : i1)
  ^bb2(%10: i1):  // 2 preds: ^bb0, ^bb1
    %true_2 = arith.constant true
    cf.cond_br %10, ^bb4(%true_2 : i1), ^bb3
  ^bb3:  // pred: ^bb2
    %cst_3 = arith.constant 1.250000e-01 : f64
    %11 = arith.negf %cst_3 : f64
    %12 = call @classify(%11) : (f64) -> i32
    %c0_i32_4 = arith.constant 0 : i32
    %13 = arith.cmpi ne, %12, %c0_i32_4 : i32
    %false = arith.constant false
    %14 = arith.cmpi eq, %13, %false : i1
    %15 = arith.extui %14 : i1 to i32
    %c0_i32_5 = arith.constant 0 : i32
    %16 = arith.cmpi ne, %15, %c0_i32_5 : i32
    cf.br ^bb4(%16 : i1)
  ^bb4(%17: i1):  // 2 preds: ^bb2, ^bb3
    cf.cond_br %17, ^bb5, ^bb6
  ^bb5:  // pred: ^bb4
    %c1_i32 = arith.constant 1 : i32
    return %c1_i32 : i32
  ^bb6:  // pred: ^bb4
    %cst_6 = arith.constant 7.500000e-01 : f32
    %18 = arith.negf %cst_6 : f32
    tensorium.store %18, %4 : <f32>
    %c0_i32_7 = arith.constant 0 : i32
    tensorium.store %c0_i32_7, %3 : <i32>
    cf.br ^bb7
  ^bb7:  // 2 preds: ^bb6, ^bb11
    %19 = tensorium.load %4 : <f32>
    %cst_8 = arith.constant 0.000000e+00 : f32
    %20 = arith.cmpf une, %19, %cst_8 : f32
    cf.cond_br %20, ^bb8, ^bb9
  ^bb8:  // pred: ^bb7
    %21 = tensorium.load %4 : <f32>
    %cst_9 = arith.constant 2.500000e-01 : f32
    %22 = arith.addf %21, %cst_9 : f32
    tensorium.store %22, %4 : <f32>
    %23 = tensorium.load %3 : <i32>
    %c1_i32_10 = arith.constant 1 : i32
    %24 = arith.addi %23, %c1_i32_10 : i32
    tensorium.store %24, %3 : <i32>
    %c3_i32 = arith.constant 3 : i32
    %25 = arith.cmpi sgt, %24, %c3_i32 : i32
    cf.cond_br %25, ^bb10, ^bb11
  ^bb9:  // pred: ^bb7
    %26 = tensorium.load %3 : <i32>
    %c3_i32_11 = arith.constant 3 : i32
    %27 = arith.cmpi ne, %26, %c3_i32_11 : i32
    cf.cond_br %27, ^bb12, ^bb13
  ^bb10:  // pred: ^bb8
    %c2_i32 = arith.constant 2 : i32
    return %c2_i32 : i32
  ^bb11:  // pred: ^bb8
    cf.br ^bb7
  ^bb12:  // pred: ^bb9
    %c3_i32_12 = arith.constant 3 : i32
    return %c3_i32_12 : i32
  ^bb13:  // pred: ^bb9
    %cst_13 = arith.constant 1.500000e+00 : f64
    tensorium.store %cst_13, %2 : <f64>
    cf.br ^bb14
  ^bb14:  // 2 preds: ^bb13, ^bb16
    %28 = tensorium.load %2 : <f64>
    %cst_14 = arith.constant 0.000000e+00 : f64
    %29 = arith.cmpf une, %28, %cst_14 : f64
    cf.cond_br %29, ^bb15, ^bb17
  ^bb15:  // pred: ^bb14
    %30 = tensorium.load %3 : <i32>
    %c1_i32_15 = arith.constant 1 : i32
    %31 = arith.subi %30, %c1_i32_15 : i32
    tensorium.store %31, %3 : <i32>
    %c0_i32_16 = arith.constant 0 : i32
    %32 = arith.cmpi slt, %31, %c0_i32_16 : i32
    cf.cond_br %32, ^bb18, ^bb19
  ^bb16:  // pred: ^bb19
    %33 = tensorium.load %2 : <f64>
    %cst_17 = arith.constant 5.000000e-01 : f64
    %34 = arith.subf %33, %cst_17 : f64
    tensorium.store %34, %2 : <f64>
    cf.br ^bb14
  ^bb17:  // pred: ^bb14
    %35 = tensorium.load %3 : <i32>
    %c0_i32_18 = arith.constant 0 : i32
    %36 = arith.cmpi ne, %35, %c0_i32_18 : i32
    cf.cond_br %36, ^bb20, ^bb21
  ^bb18:  // pred: ^bb15
    %c4_i32 = arith.constant 4 : i32
    return %c4_i32 : i32
  ^bb19:  // pred: ^bb15
    cf.br ^bb16
  ^bb20:  // pred: ^bb17
    %c5_i32 = arith.constant 5 : i32
    return %c5_i32 : i32
  ^bb21:  // pred: ^bb17
    %cst_19 = arith.constant 0.000000e+00 : f32
    %37 = arith.negf %cst_19 : f32
    tensorium.store %37, %1 : <f32>
    %38 = tensorium.load %1 : <f32>
    %cst_20 = arith.constant 1.000000e+00 : f32
    %39 = arith.addf %38, %cst_20 : f32
    tensorium.store %39, %1 : <f32>
    %cst_21 = arith.constant 0.000000e+00 : f32
    %40 = arith.cmpf une, %38, %cst_21 : f32
    cf.cond_br %40, ^bb22, ^bb23
  ^bb22:  // pred: ^bb21
    %c6_i32 = arith.constant 6 : i32
    return %c6_i32 : i32
  ^bb23:  // pred: ^bb21
    %41 = tensorium.load %1 : <f32>
    %cst_22 = arith.constant 1.000000e+00 : f32
    %42 = arith.cmpf une, %41, %cst_22 : f32
    cf.cond_br %42, ^bb24, ^bb25
  ^bb24:  // pred: ^bb23
    %c7_i32 = arith.constant 7 : i32
    return %c7_i32 : i32
  ^bb25:  // pred: ^bb23
    %c0_i32_23 = arith.constant 0 : i32
    tensorium.store %c0_i32_23, %0 : <i32>
    %cst_24 = arith.constant 0.000000e+00 : f32
    %cst_25 = arith.constant 0.000000e+00 : f32
    %43 = arith.cmpf une, %cst_24, %cst_25 : f32
    %false_26 = arith.constant false
    cf.cond_br %43, ^bb26, ^bb27(%false_26 : i1)
  ^bb26:  // pred: ^bb25
    %44 = tensorium.load %0 : <i32>
    %c1_i32_27 = arith.constant 1 : i32
    %45 = arith.addi %44, %c1_i32_27 : i32
    tensorium.store %45, %0 : <i32>
    %c0_i32_28 = arith.constant 0 : i32
    %46 = arith.cmpi ne, %45, %c0_i32_28 : i32
    cf.br ^bb27(%46 : i1)
  ^bb27(%47: i1):  // 2 preds: ^bb25, ^bb26
    cf.cond_br %47, ^bb28, ^bb29
  ^bb28:  // pred: ^bb27
    %c8_i32 = arith.constant 8 : i32
    return %c8_i32 : i32
  ^bb29:  // pred: ^bb27
    %cst_29 = arith.constant 5.000000e-01 : f64
    %48 = arith.negf %cst_29 : f64
    %cst_30 = arith.constant 0.000000e+00 : f64
    %49 = arith.cmpf une, %48, %cst_30 : f64
    %true_31 = arith.constant true
    cf.cond_br %49, ^bb31(%true_31 : i1), ^bb30
  ^bb30:  // pred: ^bb29
    %50 = tensorium.load %0 : <i32>
    %c1_i32_32 = arith.constant 1 : i32
    %51 = arith.addi %50, %c1_i32_32 : i32
    tensorium.store %51, %0 : <i32>
    %c0_i32_33 = arith.constant 0 : i32
    %52 = arith.cmpi ne, %51, %c0_i32_33 : i32
    cf.br ^bb31(%52 : i1)
  ^bb31(%53: i1):  // 2 preds: ^bb29, ^bb30
    %54 = arith.extui %53 : i1 to i32
    %c1_i32_34 = arith.constant 1 : i32
    %55 = arith.cmpi ne, %54, %c1_i32_34 : i32
    %true_35 = arith.constant true
    cf.cond_br %55, ^bb33(%true_35 : i1), ^bb32
  ^bb32:  // pred: ^bb31
    %56 = tensorium.load %0 : <i32>
    %c0_i32_36 = arith.constant 0 : i32
    %57 = arith.cmpi ne, %56, %c0_i32_36 : i32
    cf.br ^bb33(%57 : i1)
  ^bb33(%58: i1):  // 2 preds: ^bb31, ^bb32
    cf.cond_br %58, ^bb34, ^bb35
  ^bb34:  // pred: ^bb33
    %c9_i32 = arith.constant 9 : i32
    return %c9_i32 : i32
  ^bb35:  // pred: ^bb33
    %59 = tensorium.load %1 : <f32>
    %cst_37 = arith.constant 0.000000e+00 : f32
    %60 = arith.cmpf une, %59, %cst_37 : f32
    %false_38 = arith.constant false
    %61 = arith.cmpi eq, %60, %false_38 : i1
    %62 = arith.extui %61 : i1 to i32
    %c0_i32_39 = arith.constant 0 : i32
    %63 = arith.cmpi ne, %62, %c0_i32_39 : i32
    %true_40 = arith.constant true
    cf.cond_br %63, ^bb37(%true_40 : i1), ^bb36
  ^bb36:  // pred: ^bb35
    %cst_41 = arith.constant 0.000000e+00 : f64
    %64 = arith.negf %cst_41 : f64
    %cst_42 = arith.constant 0.000000e+00 : f64
    %65 = arith.cmpf une, %64, %cst_42 : f64
    %false_43 = arith.constant false
    %66 = arith.cmpi eq, %65, %false_43 : i1
    %67 = arith.extui %66 : i1 to i32
    %c1_i32_44 = arith.constant 1 : i32
    %68 = arith.cmpi ne, %67, %c1_i32_44 : i32
    cf.br ^bb37(%68 : i1)
  ^bb37(%69: i1):  // 2 preds: ^bb35, ^bb36
    cf.cond_br %69, ^bb38, ^bb39
  ^bb38:  // pred: ^bb37
    %c10_i32 = arith.constant 10 : i32
    return %c10_i32 : i32
  ^bb39:  // pred: ^bb37
    %70 = tensorium.load %1 : <f32>
    %cst_45 = arith.constant 0.000000e+00 : f32
    %71 = arith.cmpf une, %70, %cst_45 : f32
    cf.cond_br %71, ^bb40, ^bb41
  ^bb40:  // pred: ^bb39
    %cst_46 = arith.constant 2.500000e+00 : f32
    cf.br ^bb42(%cst_46 : f32)
  ^bb41:  // pred: ^bb39
    %72 = tensorium.load %0 : <i32>
    %c1_i32_47 = arith.constant 1 : i32
    %73 = arith.addi %72, %c1_i32_47 : i32
    tensorium.store %73, %0 : <i32>
    %74 = arith.sitofp %73 : i32 to f32
    cf.br ^bb42(%74 : f32)
  ^bb42(%75: f32):  // 2 preds: ^bb40, ^bb41
    %76 = arith.extf %75 : f32 to f64
    %cst_48 = arith.constant 2.500000e+00 : f64
    %77 = arith.cmpf une, %76, %cst_48 : f64
    %true_49 = arith.constant true
    cf.cond_br %77, ^bb44(%true_49 : i1), ^bb43
  ^bb43:  // pred: ^bb42
    %78 = tensorium.load %0 : <i32>
    %c0_i32_50 = arith.constant 0 : i32
    %79 = arith.cmpi ne, %78, %c0_i32_50 : i32
    cf.br ^bb44(%79 : i1)
  ^bb44(%80: i1):  // 2 preds: ^bb42, ^bb43
    cf.cond_br %80, ^bb45, ^bb46
  ^bb45:  // pred: ^bb44
    %c11_i32 = arith.constant 11 : i32
    return %c11_i32 : i32
  ^bb46:  // pred: ^bb44
    %c0_i32_51 = arith.constant 0 : i32
    return %c0_i32_51 : i32
  }
}

