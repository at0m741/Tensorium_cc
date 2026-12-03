import Mathlib

namespace Tensorium.Polyhedral

def LegalSchedule
    {Iteration Time : Type}
    (dep : Iteration → Iteration → Prop)
    (before : Time → Time → Prop)
    (schedule : Iteration → Time) : Prop :=
  ∀ x y, dep x y →
    before (schedule x) (schedule y)

def Violations
    {Iteration Time : Type}
    (dep : Iteration → Iteration → Prop)
    (before : Time → Time → Prop)
    (schedule : Iteration → Time) :
    Set (Iteration × Iteration) :=
  { p |
    dep p.1 p.2 ∧
    ¬ before (schedule p.1) (schedule p.2) }

theorem legal_iff_no_violations
    {Iteration Time : Type}
    (dep : Iteration → Iteration → Prop)
    (before : Time → Time → Prop)
    (schedule : Iteration → Time) :
    LegalSchedule dep before schedule ↔
      Violations dep before schedule = ∅ := by
  classical
  constructor
  · intro h
    apply Set.eq_empty_iff_forall_notMem.mpr
    intro p hp
    exact hp.2 (h p.1 p.2 hp.1)
  · intro h x y hd
    by_contra hn
    have hm :
        (x, y) ∈ Violations dep before schedule :=
      ⟨hd, hn⟩
    rw [h] at hm
    exact hm

end Tensorium.Polyhedral
